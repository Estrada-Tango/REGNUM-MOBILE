package com.multirium.mobile.launcher.fragments;

import android.app.Activity;
import android.content.Context;
import android.os.Bundle;
import android.view.LayoutInflater;
import android.view.View;
import android.view.ViewGroup;
import android.widget.Toast;

import androidx.constraintlayout.widget.ConstraintLayout;
import androidx.fragment.app.Fragment;

import com.multirium.mobile.R;
import com.multirium.mobile.launcher.Utils;
import com.multirium.mobile.databinding.LauncherDownloadBinding;

import java.io.BufferedInputStream;
import java.io.ByteArrayOutputStream;
import java.io.File;
import java.io.FileInputStream;
import java.io.FileOutputStream;
import java.io.InputStream;
import java.net.HttpURLConnection;
import java.net.URL;
import java.net.URLEncoder;
import java.nio.charset.StandardCharsets;
import java.util.regex.Matcher;
import java.util.regex.Pattern;
import java.util.zip.ZipEntry;
import java.util.zip.ZipFile;
import java.util.zip.ZipInputStream;

public class DownloadFilesFragment extends Fragment {

    private LauncherDownloadBinding binding;

    private static final String FILE_ID =
            "1Dlc9RxQHrlIDQFPlpHuc58TpwR6Eytpl";

    private volatile boolean cancelled = false;

    @Override
    public View onCreateView(
            LayoutInflater inflater,
            ViewGroup container,
            Bundle savedInstanceState
    ) {
        binding = LauncherDownloadBinding.inflate(
                inflater, container, false
        );

        ConstraintLayout root = binding.getRoot();
        startDownload();

        return root;
    }

    private void startDownload() {
        File targetDir = requireContext().getExternalFilesDir(null);

        if (targetDir == null) {
            showError("Не удалось открыть папку игры");
            return;
        }

        if (Utils.hasNewCache(targetDir)) {
            binding.loadingText.setText(
                    "Новый кеш уже обнаружен."
            );
            return;
        }

        cancelled = false;

        Context appContext = requireContext().getApplicationContext();

        File zipFile = new File(
                appContext.getCacheDir(),
                "REGNUM_GAME.zip"
        );

        binding.loadingText.setText("Подготовка загрузки...");
        binding.loadingPercent.setText("0%");
        binding.progressBar.setProgress(0);

        new Thread(() -> {
            try {
                downloadZip(zipFile);
                checkZip(zipFile);

                updateProgress("Распаковка файлов игры...", 100);

                unzip(zipFile, targetDir);

                Utils.prepareClientSettings(appContext);

                if (!Utils.isGameInstalled()) {
                    throw new Exception(
                            "После распаковки не найдены необходимые файлы игры"
                    );
                }

                zipFile.delete();

                Activity activity = getActivity();

                if (activity != null && isAdded()) {
                    activity.runOnUiThread(() -> {
                        if (binding == null || !isAdded()) return;

                        Toast.makeText(
                                activity,
                                "Игра успешно установлена!",
                                Toast.LENGTH_LONG
                        ).show();

                        requireActivity()
                                .getSupportFragmentManager()
                                .beginTransaction()
                                .replace(
                                        R.id.fragmentContainer,
                                        new MainFragment()
                                )
                                .commit();
                    });
                }

            } catch (Exception e) {
                zipFile.delete();

                android.util.Log.e(
                        "REGNUM_DOWNLOAD",
                        "Download or installation failed",
                        e
                );

                showError(
                        "Ошибка установки: " +
                        (e.getMessage() == null
                                ? "неизвестная ошибка"
                                : e.getMessage())
                );
            }
        }).start();
    }

    private void downloadZip(File destination) throws Exception {
        String firstUrl =
                "https://drive.google.com/uc?export=download&id="
                        + FILE_ID;

        HttpURLConnection first = openConnection(firstUrl);

        InputStream firstStream = first.getInputStream();
        byte[] firstHeader = readHeader(firstStream);

        if (isZip(firstHeader)) {
            saveStream(
                    firstStream,
                    firstHeader,
                    first.getContentLengthLong(),
                    destination
            );
            first.disconnect();
            return;
        }

        String html;

        try {
            html = readHtml(firstStream, firstHeader);
        } finally {
            first.disconnect();
        }

        Matcher matcher = Pattern.compile(
                "name=[\"']uuid[\"']\\s+value=[\"']([^\"']+)"
        ).matcher(html);

        if (!matcher.find()) {
            throw new Exception(
                    "Google Drive не предоставил подтверждение скачивания"
            );
        }

        String uuid = matcher.group(1);

        String confirmUrl =
                "https://drive.usercontent.google.com/download"
                        + "?id=" + FILE_ID
                        + "&export=download"
                        + "&confirm=t"
                        + "&uuid=" + URLEncoder.encode(
                                uuid,
                                "UTF-8"
                        );

        HttpURLConnection confirmed =
                openConnection(confirmUrl);

        InputStream confirmedStream =
                confirmed.getInputStream();

        byte[] confirmedHeader =
                readHeader(confirmedStream);

        if (!isZip(confirmedHeader)) {
            String response = readHtml(
                    confirmedStream,
                    confirmedHeader
            );

            confirmed.disconnect();

            throw new Exception(
                    "Google Drive вернул страницу вместо ZIP: "
                            + response.substring(
                                    0,
                                    Math.min(250, response.length())
                            )
            );
        }

        saveStream(
                confirmedStream,
                confirmedHeader,
                confirmed.getContentLengthLong(),
                destination
        );

        confirmed.disconnect();
    }

    private HttpURLConnection openConnection(String address)
            throws Exception {

        HttpURLConnection connection =
                (HttpURLConnection) new URL(address).openConnection();

        connection.setRequestMethod("GET");
        connection.setInstanceFollowRedirects(true);
        connection.setConnectTimeout(30000);
        connection.setReadTimeout(60000);
        connection.setRequestProperty(
                "User-Agent",
                "Mozilla/5.0 (Android) REGNUM-MOBILE"
        );

        int code = connection.getResponseCode();

        if (code < 200 || code >= 300) {
            connection.disconnect();
            throw new Exception(
                    "Ошибка сервера Google Drive: HTTP " + code
            );
        }

        return connection;
    }

    private byte[] readHeader(InputStream input) throws Exception {
        byte[] header = new byte[8];
        int count = 0;

        while (count < header.length) {
            int read = input.read(
                    header,
                    count,
                    header.length - count
            );

            if (read == -1) break;
            count += read;
        }

        if (count == header.length) return header;

        byte[] result = new byte[count];
        System.arraycopy(header, 0, result, 0, count);
        return result;
    }

    private boolean isZip(byte[] header) {
        return header.length >= 4
                && header[0] == 'P'
                && header[1] == 'K'
                && (
                    header[2] == 3 && header[3] == 4
                    || header[2] == 5 && header[3] == 6
                    || header[2] == 7 && header[3] == 8
                );
    }

    private String readHtml(
            InputStream input,
            byte[] header
    ) throws Exception {

        ByteArrayOutputStream output =
                new ByteArrayOutputStream();

        output.write(header);

        byte[] buffer = new byte[4096];
        int read;

        while ((read = input.read(buffer)) != -1) {
            if (output.size() + read > 1024 * 1024) {
                throw new Exception(
                        "Слишком большая страница ответа Google Drive"
                );
            }

            output.write(buffer, 0, read);
        }

        return new String(
                output.toByteArray(),
                StandardCharsets.UTF_8
        );
    }

    private void saveStream(
            InputStream input,
            byte[] header,
            long totalBytes,
            File destination
    ) throws Exception {

        long downloaded = 0;

        try (
                InputStream in = new BufferedInputStream(input);
                FileOutputStream out =
                        new FileOutputStream(destination)
        ) {
            out.write(header);
            downloaded += header.length;

            byte[] buffer = new byte[64 * 1024];
            int read;

            while ((read = in.read(buffer)) != -1) {
                if (cancelled) {
                    throw new Exception("Загрузка отменена");
                }

                out.write(buffer, 0, read);
                downloaded += read;

                if (totalBytes > 0) {
                    int percent = (int) Math.min(
                            100,
                            downloaded * 100L / totalBytes
                    );

                    updateProgress(
                            "Загрузка файлов игры...",
                            percent
                    );
                } else {
                    updateProgress(
                            "Загрузка файлов игры...",
                            0
                    );
                }
            }

            out.flush();
        }
    }

    private void checkZip(File zipFile) throws Exception {
        if (!zipFile.isFile() || zipFile.length() < 4) {
            throw new Exception("Архив не найден или пуст");
        }

        try (ZipFile zip = new ZipFile(zipFile)) {
            if (zip.size() == 0) {
                throw new Exception("Архив не содержит файлов");
            }
        }
    }

    private void unzip(
            File zipFile,
            File targetDir
    ) throws Exception {

        String targetPath =
                targetDir.getCanonicalPath() + File.separator;

        try (
                ZipInputStream zis = new ZipInputStream(
                        new FileInputStream(zipFile)
                )
        ) {
            ZipEntry entry;
            byte[] buffer = new byte[64 * 1024];

            int entries = 0;

            while ((entry = zis.getNextEntry()) != null) {
                if (cancelled) {
                    throw new Exception("Распаковка отменена");
                }

                entries++;

                if (entries > 100000) {
                    throw new Exception(
                            "В архиве слишком много файлов"
                    );
                }

                File outputFile = new File(
                        targetDir,
                        entry.getName()
                );

                String outputPath =
                        outputFile.getCanonicalPath();

                if (!outputPath.startsWith(targetPath)) {
                    throw new Exception(
                            "Обнаружен небезопасный путь в архиве"
                    );
                }

                if (entry.isDirectory()) {
                    if (!outputFile.exists()
                            && !outputFile.mkdirs()) {
                        throw new Exception(
                                "Не удалось создать папку"
                        );
                    }
                } else {
                    File parent = outputFile.getParentFile();

                    if (parent != null
                            && !parent.exists()
                            && !parent.mkdirs()) {
                        throw new Exception(
                                "Не удалось создать папку игры"
                        );
                    }

                    try (FileOutputStream out =
                                 new FileOutputStream(outputFile)) {

                        int read;

                        while ((read = zis.read(buffer)) != -1) {
                            out.write(buffer, 0, read);
                        }
                    }
                }

                zis.closeEntry();
            }

            if (entries == 0) {
                throw new Exception("Архив пуст");
            }
        }
    }

    private void updateProgress(
            String message,
            int percent
    ) {
        Activity activity = getActivity();

        if (activity == null) return;

        activity.runOnUiThread(() -> {
            if (binding == null) return;

            binding.loadingText.setText(message);

            if (percent > 0) {
                binding.loadingPercent.setText(
                        percent + "%"
                );

                binding.progressBar.setProgress(percent);
            }
        });
    }

    private void showError(String message) {
        Activity activity = getActivity();

        if (activity == null) return;

        activity.runOnUiThread(() -> {
            if (binding == null) return;

            binding.loadingText.setText(message);

            Toast.makeText(
                    activity,
                    message,
                    Toast.LENGTH_LONG
            ).show();
        });
    }

    @Override
    public void onDestroyView() {
        cancelled = true;
        binding = null;
        super.onDestroyView();
    }
}
