package com.multirium.mobile.launcher.fragments;

import android.os.Bundle;
import android.os.Environment;
import android.view.LayoutInflater;
import android.view.View;
import android.view.ViewGroup;
import android.widget.Toast;

import androidx.constraintlayout.widget.ConstraintLayout;
import androidx.fragment.app.Fragment;

import com.multirium.mobile.R;
import com.multirium.mobile.launcher.Utils;
import com.multirium.mobile.databinding.LauncherDownloadBinding;
import com.liulishuo.filedownloader.BaseDownloadTask;
import com.liulishuo.filedownloader.FileDownloadSampleListener;
import com.liulishuo.filedownloader.FileDownloader;

import java.io.File;
import java.io.FileInputStream;
import java.io.FileOutputStream;
import java.util.Formatter;
import java.util.zip.ZipEntry;
import java.util.zip.ZipInputStream;

public class DownloadFilesFragment extends Fragment {

    private LauncherDownloadBinding binding;

    private static final String URL =
            "https://www.dropbox.com/scl/fi/fv4omcf3xewjeamppml7v/cache.zip?rlkey=87g8hsqwxngnydchb5vr3wvbj&st=xunedfwy&dl=1";

    @Override
    public View onCreateView(
            LayoutInflater inflater,
            ViewGroup container,
            Bundle savedInstanceState
    ) {
        binding = LauncherDownloadBinding.inflate(inflater, container, false);
        ConstraintLayout root = binding.getRoot();

        FileDownloader.setup(requireContext());
        startDownload();

        return root;
    }

    private void startDownload() {
        if (Utils.hasNewCache(requireContext().getExternalFilesDir(null))) {
            binding.loadingText.setText("Новый кеш обнаружен. Старая загрузка отключена.");
            return;
        }
        File downloads = Environment.getExternalStoragePublicDirectory(
                Environment.DIRECTORY_DOWNLOADS
        );

        File zipFile = new File(downloads, "cache.zip");

        FileDownloader.getImpl()
                .create(URL)
                .setPath(zipFile.getAbsolutePath())
                .setCallbackProgressTimes(100)
                .setMinIntervalUpdateSpeed(100)
                .setListener(new FileDownloadSampleListener() {

                    @Override
                    protected void progress(
                            BaseDownloadTask task,
                            int soFarBytes,
                            int totalBytes
                    ) {
                        int percent = (int) (soFarBytes * 100L / totalBytes);

                        binding.loadingText.setText("Загрузка файлов игры...");
                        binding.loadingPercent.setText(
                                new Formatter().format(
                                        "%d%%",
                                        percent
                                ).toString()
                        );

                        binding.progressBar.setProgress(percent);
                    }

                    @Override
                    protected void completed(BaseDownloadTask task) {
                        binding.loadingText.setText("Распаковка...");
                        binding.loadingPercent.setText("2/2");

                        unzipAsync(task.getTargetFilePath());
                    }

                    @Override
                    protected void error(
                            BaseDownloadTask task,
                            Throwable e
                    ) {
                        Toast.makeText(
                                requireContext(),
                                "Ошибка загрузки",
                                Toast.LENGTH_SHORT
                        ).show();
                    }
                }).start();
    }

    private void unzipAsync(String zipPath) {
        new Thread(() -> {
            try {
                File targetDir =
                        requireContext().getExternalFilesDir(null);

                if (Utils.hasNewCache(targetDir)) {
                    throw new java.io.IOException("Refusing legacy extraction over new cache");
                }
                unzip(new File(zipPath), targetDir);

                new File(zipPath).delete();

                requireActivity().runOnUiThread(() -> {
                    Toast.makeText(
                            requireContext(),
                            "Игра успешно установлена!",
                            Toast.LENGTH_SHORT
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

            } catch (Exception e) {
                requireActivity().runOnUiThread(() ->
                        Toast.makeText(
                                requireContext(),
                                "Ошибка распаковки",
                                Toast.LENGTH_SHORT
                        ).show()
                );
            }
        }).start();
    }

    private void unzip(File zipFile, File targetDir) throws Exception {
        ZipInputStream zis =
                new ZipInputStream(new FileInputStream(zipFile));

        ZipEntry entry;
        byte[] buffer = new byte[4096];

        while ((entry = zis.getNextEntry()) != null) {
            File newFile = new File(targetDir, entry.getName());

            if (entry.isDirectory()) {
                newFile.mkdirs();
            } else {
                new File(newFile.getParent()).mkdirs();

                FileOutputStream fos =
                        new FileOutputStream(newFile);

                int len;
                while ((len = zis.read(buffer)) > 0) {
                    fos.write(buffer, 0, len);
                }

                fos.close();
            }
        }

        zis.close();
    }

    @Override
    public void onDestroyView() {
        super.onDestroyView();
        binding = null;
    }
}