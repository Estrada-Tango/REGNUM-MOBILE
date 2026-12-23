package com.multirium.mobile.launcher.services.impl;

import android.app.Activity;
import android.view.Gravity;
import android.view.LayoutInflater;
import android.view.View;
import android.view.ViewGroup;
import android.widget.TextView;
import android.widget.Toast;


import com.multirium.mobile.R;
import com.multirium.mobile.services.ActivityService;

import java.io.File;

public class ActivityServiceImpl implements ActivityService {

    @Override
    public void showErrorMessage(String message, Activity activity) {

        LayoutInflater inflater = activity.getLayoutInflater();

        Toast toast = new Toast(activity.getApplicationContext());
        toast.setGravity(Gravity.BOTTOM, 0, 0);
        toast.setDuration(Toast.LENGTH_LONG);
        toast.show();
    }

    @Override
    public void showInfoMessage(String message, Activity activity) {
        LayoutInflater inflater = activity.getLayoutInflater();

        Toast toast = new Toast(activity.getApplicationContext());
        toast.setGravity(Gravity.BOTTOM, 0, 0);
        toast.setDuration(Toast.LENGTH_LONG);
        toast.show();
    }

    @Override
    public void showBigMessage(String message, Activity activity) {
        Toast.makeText(activity, message, Toast.LENGTH_LONG)
                .show();
    }

    @Override
    public boolean isGameFileInstall(Activity activity, String filePath) {
        String fileFullPath = activity.getExternalFilesDir(null).toString()
                .concat(filePath);

        File file = new File(fileFullPath);
        return file.exists();
    }
}
