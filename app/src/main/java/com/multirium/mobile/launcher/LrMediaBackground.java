package com.multirium.mobile.launcher;

import android.content.Context;
import android.graphics.Matrix;
import android.graphics.SurfaceTexture;
import android.media.MediaPlayer;
import android.net.Uri;
import android.view.Surface;
import android.view.TextureView;
import android.view.View;
import android.widget.FrameLayout;
import android.widget.ImageView;

/** Local media only. Releases playback when the page is hidden or detached. */
public final class LrMediaBackground extends FrameLayout implements TextureView.SurfaceTextureListener {
    private final TextureView texture;
    private final ImageView poster;
    private final int videoRes, musicRes;
    private MediaPlayer video, music;
    private Surface surface;
    private boolean allowed=true;
    private int vw,vh;
    public LrMediaBackground(Context c,int posterRes,int videoRes,int musicRes) {
        super(c); this.videoRes=videoRes; this.musicRes=musicRes;
        poster=new ImageView(c); poster.setImageResource(posterRes); poster.setScaleType(ImageView.ScaleType.CENTER_CROP);
        addView(poster,new LayoutParams(-1,-1));
        texture=new TextureView(c); texture.setOpaque(false); texture.setAlpha(0f); texture.setSurfaceTextureListener(this);
        addView(texture,new LayoutParams(-1,-1));
    }
    public void setPlaybackAllowed(boolean yes) { allowed=yes; refresh(); }
    private void refresh() {
        if(texture==null) return;
        if(!allowed || !isAttachedToWindow() || !isShown() || !hasWindowFocus() || getWindowVisibility()!=View.VISIBLE) { stop(); return; }
        if(!texture.isAvailable() || texture.getSurfaceTexture()==null) return;
        if(video==null) startVideo(texture.getSurfaceTexture());
        if(music==null) {
            try { music=MediaPlayer.create(getContext(),musicRes); if(music!=null){music.setLooping(true);music.setVolume(.7f,.7f);music.start();} }
            catch(Exception e){releaseMusic();}
        }
    }
    private void startVideo(SurfaceTexture st) {
        try {
            surface=new Surface(st); video=new MediaPlayer(); final MediaPlayer p=video;
            p.setDataSource(getContext(),Uri.parse("android.resource://"+getContext().getPackageName()+"/"+videoRes));
            p.setSurface(surface); p.setLooping(true); p.setVolume(0,0);
            p.setOnVideoSizeChangedListener((mp,w,h)->{if(mp==video){vw=w;vh=h;crop();}});
            p.setOnPreparedListener(mp->{if(mp!=video)return; if(!allowed || !isShown()){stop();return;} mp.start();});
            p.setOnInfoListener((mp,what,extra)->{if(mp==video && what==MediaPlayer.MEDIA_INFO_VIDEO_RENDERING_START)texture.setAlpha(1f);return false;});
            p.setOnErrorListener((mp,what,extra)->{if(mp==video)releaseVideo();return true;}); p.prepareAsync();
        } catch(Exception e) { releaseVideo(); }
    }
    private void crop(){if(vw<=0||vh<=0||texture.getWidth()==0||texture.getHeight()==0)return;float w=texture.getWidth(),h=texture.getHeight();float ratio=(float)vw/vh,screen=w/h;Matrix m=new Matrix();m.setScale(Math.max(1f,ratio/screen),Math.max(1f,screen/ratio),w/2,h/2);texture.setTransform(m);}
    private void releaseVideo(){if(texture!=null)texture.setAlpha(0f);if(video!=null){MediaPlayer p=video;video=null;try{p.release();}catch(Exception ignored){}}if(surface!=null){surface.release();surface=null;}}
    private void releaseMusic(){if(music!=null){MediaPlayer p=music;music=null;try{p.release();}catch(Exception ignored){}}}
    private void stop(){releaseVideo();releaseMusic();}
    @Override protected void onAttachedToWindow(){super.onAttachedToWindow();post(this::refresh);}
    @Override protected void onDetachedFromWindow(){stop();super.onDetachedFromWindow();}
    @Override protected void onVisibilityChanged(View changed,int visibility){super.onVisibilityChanged(changed,visibility);if(texture!=null)refresh();}
    @Override protected void onWindowVisibilityChanged(int visibility){super.onWindowVisibilityChanged(visibility);if(texture!=null)refresh();}
    @Override public void onWindowFocusChanged(boolean focused){super.onWindowFocusChanged(focused);if(texture!=null)refresh();}
    @Override public void onSurfaceTextureAvailable(SurfaceTexture s,int w,int h){refresh();}
    @Override public void onSurfaceTextureSizeChanged(SurfaceTexture s,int w,int h){crop();}
    @Override public boolean onSurfaceTextureDestroyed(SurfaceTexture s){stop();return true;}
    @Override public void onSurfaceTextureUpdated(SurfaceTexture s){}
}
