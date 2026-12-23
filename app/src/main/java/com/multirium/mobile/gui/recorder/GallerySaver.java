package com.multirium.mobile.gui.recorder;
import android.content.*;
import android.net.Uri;
import android.os.*;
import android.provider.MediaStore;
import android.media.MediaScannerConnection;
import java.io.*;
import java.text.SimpleDateFormat;
import java.util.*;
final class GallerySaver {
    static void save(Context c, File src, boolean replay) throws IOException {
        String name="AXIOM_"+(replay?"Replay_":"")+new SimpleDateFormat("yyyyMMdd_HHmmss_SSS",Locale.US).format(new Date())+".mp4";
        if (Build.VERSION.SDK_INT>=29) {
            ContentResolver r=c.getContentResolver(); ContentValues v=new ContentValues();
            v.put(MediaStore.Video.Media.DISPLAY_NAME,name); v.put(MediaStore.Video.Media.MIME_TYPE,"video/mp4");
            v.put(MediaStore.Video.Media.RELATIVE_PATH,Environment.DIRECTORY_DCIM+"/AXIOM"); v.put(MediaStore.Video.Media.IS_PENDING,1);
            Uri uri=r.insert(MediaStore.Video.Media.EXTERNAL_CONTENT_URI,v); if(uri==null)throw new IOException("MediaStore insert failed");
            try { try(OutputStream out=r.openOutputStream(uri)){if(out==null)throw new IOException("No output"); copy(src,out);}
                v.clear();v.put(MediaStore.Video.Media.IS_PENDING,0);r.update(uri,v,null,null);
            } catch(Exception e){r.delete(uri,null,null);throw new IOException(e);}
        } else {
            File dir=new File(Environment.getExternalStoragePublicDirectory(Environment.DIRECTORY_DCIM),"AXIOM");
            if(!dir.exists()&&!dir.mkdirs())throw new IOException("Cannot create DCIM/AXIOM");
            File dst=new File(dir,name);try(OutputStream out=new FileOutputStream(dst)){copy(src,out);}catch(IOException e){dst.delete();throw e;}
            MediaScannerConnection.scanFile(c,new String[]{dst.getAbsolutePath()},new String[]{"video/mp4"},null);
        }
    }
    private static void copy(File src,OutputStream out)throws IOException{try(InputStream in=new FileInputStream(src)){byte[] b=new byte[128*1024];int n;while((n=in.read(b))!=-1)out.write(b,0,n);}}
}
