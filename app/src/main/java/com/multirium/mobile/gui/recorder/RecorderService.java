package com.multirium.mobile.gui.recorder;
import android.Manifest;
import android.app.*;
import android.content.*;
import android.content.pm.PackageManager;
import android.content.pm.ServiceInfo;
import android.hardware.display.*;
import android.media.*;
import android.media.projection.*;
import android.os.*;
import android.util.Log;
import android.view.Surface;
import android.widget.Toast;
import com.multirium.mobile.R;
import java.io.*;
import java.nio.ByteBuffer;
import java.util.ArrayList;

/** Android-native adaptation of the recorder workflow, without Flutter or external telemetry. */
public final class RecorderService extends Service {
    public static final String STOP="com.multirium.mobile.recorder.STOP";
    public static volatile int state=0; // 0 idle, 1 starting, 2 record, 3 replay, 4 saving
    public static volatile boolean microphoneActive=false;
    private volatile boolean stopping; private Thread worker;
    private MediaProjection projection; private VirtualDisplay display;
    private final Handler main=new Handler(Looper.getMainLooper());
    private static final String CHANNEL="axiom_recording";private static final int NOTIFICATION=5201;
    @Override public IBinder onBind(Intent intent){return null;}
    @Override public int onStartCommand(Intent intent,int flags,int id){
        if(intent==null||STOP.equals(intent.getAction())){stopping=true;if(worker==null){state=0;stopSelf();}return START_NOT_STICKY;}
        if(worker!=null)return START_NOT_STICKY;
        state=1;stopping=false;boolean mic=intent.getBooleanExtra("mic",false), replay=intent.getBooleanExtra("replay",false);
        try{
            NotificationManager nm=getSystemService(NotificationManager.class);nm.createNotificationChannel(new NotificationChannel(CHANNEL,"Запись AXIOM",NotificationManager.IMPORTANCE_LOW));
            PendingIntent stop=PendingIntent.getService(this,0,new Intent(this,RecorderService.class).setAction(STOP),PendingIntent.FLAG_IMMUTABLE|PendingIntent.FLAG_UPDATE_CURRENT);
            Notification n=new Notification.Builder(this,CHANNEL).setSmallIcon(android.R.drawable.presence_video_online).setContentTitle(replay?"AXIOM • Мгновенный повтор":"AXIOM • Запись экрана").setContentText("Нажмите «Остановить», чтобы сохранить MP4").setOngoing(true).addAction(new Notification.Action.Builder(null,"Остановить",stop).build()).build();
            if(Build.VERSION.SDK_INT>=29){int types=ServiceInfo.FOREGROUND_SERVICE_TYPE_MEDIA_PROJECTION;if(mic&&Build.VERSION.SDK_INT>=30)types|=ServiceInfo.FOREGROUND_SERVICE_TYPE_MICROPHONE;startForeground(NOTIFICATION,n,types);}else startForeground(NOTIFICATION,n);
            Intent permission=intent.getParcelableExtra("permission");if(permission==null)throw new IllegalStateException("No projection permission");
            projection=getSystemService(MediaProjectionManager.class).getMediaProjection(Activity.RESULT_OK,permission);if(projection==null)throw new IllegalStateException("Projection unavailable");
            projection.registerCallback(new MediaProjection.Callback(){@Override public void onStop(){stopping=true;}},main);
            worker=new Thread(()->capture(replay,mic,intent.getIntExtra("width",1280),intent.getIntExtra("height",720),intent.getIntExtra("dpi",160)),"AXIOM-Recorder");worker.start();
        }catch(Exception e){Log.e("AXIOMRecorder","Start",e);toast("Не удалось запустить запись: "+e.getClass().getSimpleName());finishService();}
        return START_NOT_STICKY;
    }
    private void toast(String message){main.post(()->Toast.makeText(getApplicationContext(),message,Toast.LENGTH_LONG).show());}
    private void finishService(){if(projection!=null)try{projection.stop();}catch(Exception ignored){}projection=null;microphoneActive=false;state=0;worker=null;stopForeground(true);stopSelf();}
    @Override public void onDestroy(){stopping=true;super.onDestroy();}
    @Override public void onTaskRemoved(Intent root){stopping=true;super.onTaskRemoved(root);}
    private static final class Sample {int track,flags;byte[] bytes;long pts;Sample(int t,int f,byte[] b,long p){track=t;flags=f;bytes=b;pts=p;}}
    private static final class Output implements Closeable {
        final File file;final ReplayBuffer ring;MediaMuxer mux;MediaFormat video,audio;boolean needAudio,started,finished;int vt,at=-1;long base=-1;long[] last={-1,-1};int frames;final ArrayList<Sample> pending=new ArrayList<>();
        Output(File f,ReplayBuffer r,boolean a){file=f;ring=r;needAudio=a;}
        void format(int t,MediaFormat f)throws IOException{if(t==0)video=f;else audio=f;start();}
        void start()throws IOException{if(ring!=null||started||video==null||(needAudio&&audio==null))return;mux=new MediaMuxer(file.getAbsolutePath(),MediaMuxer.OutputFormat.MUXER_OUTPUT_MPEG_4);vt=mux.addTrack(video);if(audio!=null)at=mux.addTrack(audio);mux.start();started=true;for(Sample s:pending)write(s);pending.clear();}
        void sample(Sample s)throws IOException{if(ring!=null){ring.append(s.track,s.bytes,s.pts,s.flags);return;}if(!started){if(pending.size()>90&&video!=null&&needAudio&&audio==null){needAudio=false;start();write(s);return;}if(pending.size()>240)throw new IOException("Encoder format timeout");pending.add(s);}else write(s);}
        void write(Sample s){if(base<0){if(s.track!=0||(s.flags&MediaCodec.BUFFER_FLAG_KEY_FRAME)==0)return;base=s.pts;}long pts=s.pts-base;if(pts<0||pts<=last[s.track]||(s.track==1&&at<0))return;MediaCodec.BufferInfo info=new MediaCodec.BufferInfo();info.set(0,s.bytes.length,pts,s.flags);mux.writeSampleData(s.track==0?vt:at,ByteBuffer.wrap(s.bytes),info);last[s.track]=pts;if(s.track==0)frames++;}
        boolean finish()throws IOException{if(ring!=null)return ring.export(file,video,audio);if(!started&&video!=null){needAudio=false;start();}if(started){mux.stop();started=false;mux.release();mux=null;finished=true;}return frames>0&&finished;}
        @Override public void close(){if(mux!=null){if(started)try{mux.stop();}catch(Exception ignored){}try{mux.release();}catch(Exception ignored){}}if(ring!=null)ring.close();}
    }
    private static final class Video {MediaCodec codec;Surface surface;int w,h;}
    private Video video(int width,int height,int fps,int bitrate,String mime)throws Exception{
        Video v=new Video();v.w=width;v.h=height;try{v.codec=MediaCodec.createEncoderByType(mime);MediaFormat fmt=MediaFormat.createVideoFormat(mime,width,height);fmt.setInteger(MediaFormat.KEY_COLOR_FORMAT,MediaCodecInfo.CodecCapabilities.COLOR_FormatSurface);fmt.setInteger(MediaFormat.KEY_BIT_RATE,bitrate);fmt.setInteger(MediaFormat.KEY_FRAME_RATE,fps);fmt.setInteger(MediaFormat.KEY_I_FRAME_INTERVAL,1);v.codec.configure(fmt,null,null,MediaCodec.CONFIGURE_FLAG_ENCODE);v.surface=v.codec.createInputSurface();v.codec.start();return v;}catch(Exception e){if(v.surface!=null)v.surface.release();if(v.codec!=null)v.codec.release();throw e;}
    }
    private static void drain(MediaCodec codec,int track,Output out)throws IOException{
        MediaCodec.BufferInfo info=new MediaCodec.BufferInfo();for(int i=0;i<32;i++){int index=codec.dequeueOutputBuffer(info,0);if(index==MediaCodec.INFO_TRY_AGAIN_LATER)return;if(index==MediaCodec.INFO_OUTPUT_FORMAT_CHANGED){out.format(track,codec.getOutputFormat());continue;}if(index<0)continue;try{if(info.size>0&&(info.flags&MediaCodec.BUFFER_FLAG_CODEC_CONFIG)==0){ByteBuffer b=codec.getOutputBuffer(index);if(b!=null){b.position(info.offset);b.limit(info.offset+info.size);byte[] bytes=new byte[info.size];b.get(bytes);out.sample(new Sample(track,info.flags&~MediaCodec.BUFFER_FLAG_END_OF_STREAM,bytes,info.presentationTimeUs));}}}finally{codec.releaseOutputBuffer(index,false);}}
    }
    private static long bufferSize(File dir){long n=0;File[] files=dir.listFiles();if(files!=null)for(File f:files)n+=f.length();return n;}
    private void capture(boolean replay,boolean mic,int screenW,int screenH,int dpi){
        Video video=null;MediaCodec ac=null;AudioRecord audio=null;Output output=null;File dir=null;File file=null;boolean keep=false;
        try{
            dir=new File(getCacheDir(),"axiom_rec_"+System.currentTimeMillis());if(!dir.mkdirs())throw new IOException("Cache unavailable");file=new File(dir,"capture.mp4");
            float scale=RecorderPrefs.resolution(this)/100f;float limit=Math.min(1f,1920f/Math.max(screenW,screenH));int w=Math.max(16,((int)(screenW*scale*limit)/2)*2),h=Math.max(16,((int)(screenH*scale*limit)/2)*2);
            int bitrate=5_000_000+(RecorderPrefs.quality(this)-50)*400_000;int fps=60;String mime=RecorderPrefs.get(this).getBoolean("hevc",true)?"video/hevc":"video/avc";
            if(replay){long free=dir.getUsableSpace();long possible=(free-150L*1024*1024)*8/Math.max(1,RecorderPrefs.seconds(this))/3;if(possible<1_000_000)throw new IOException("Мало свободного места для повтора");bitrate=(int)Math.min(bitrate,possible);}
            try{video=video(w,h,fps,bitrate,mime);}catch(Exception e){try{video=video(w,h,30,Math.min(bitrate,12_000_000),"video/avc");}catch(Exception e2){video=video(Math.max(16,(w/4)*2),Math.max(16,(h/4)*2),30,Math.min(bitrate,6_000_000),"video/avc");}toast("Используется совместимый режим H.264 / 30 FPS");}
            final int rate=44100;final int pcm=AudioFormat.ENCODING_PCM_16BIT;final int channel=AudioFormat.CHANNEL_IN_MONO;
            if(checkSelfPermission(Manifest.permission.RECORD_AUDIO)==PackageManager.PERMISSION_GRANTED&&(mic||Build.VERSION.SDK_INT>=29)){
                try{int buf=Math.max(8192,AudioRecord.getMinBufferSize(rate,channel,pcm)*2);AudioFormat af=new AudioFormat.Builder().setSampleRate(rate).setEncoding(pcm).setChannelMask(channel).build();AudioRecord.Builder ab=new AudioRecord.Builder().setAudioFormat(af).setBufferSizeInBytes(buf);
                    if(mic)ab.setAudioSource(MediaRecorder.AudioSource.MIC);else if(Build.VERSION.SDK_INT>=29)ab.setAudioPlaybackCaptureConfig(new AudioPlaybackCaptureConfiguration.Builder(projection).addMatchingUsage(AudioAttributes.USAGE_GAME).addMatchingUsage(AudioAttributes.USAGE_MEDIA).addMatchingUid(android.os.Process.myUid()).build());
                    audio=ab.build();if(audio.getState()!=AudioRecord.STATE_INITIALIZED)throw new IllegalStateException("Audio unavailable");audio.startRecording();if(audio.getRecordingState()!=AudioRecord.RECORDSTATE_RECORDING)throw new IllegalStateException("Audio busy");
                    ac=MediaCodec.createEncoderByType(MediaFormat.MIMETYPE_AUDIO_AAC);MediaFormat afmt=MediaFormat.createAudioFormat(MediaFormat.MIMETYPE_AUDIO_AAC,rate,1);afmt.setInteger(MediaFormat.KEY_AAC_PROFILE,MediaCodecInfo.CodecProfileLevel.AACObjectLC);afmt.setInteger(MediaFormat.KEY_BIT_RATE,128000);ac.configure(afmt,null,null,MediaCodec.CONFIGURE_FLAG_ENCODE);ac.start();microphoneActive=mic;
                }catch(Exception e){if(audio!=null){try{audio.release();}catch(Exception ignored){}audio=null;}if(ac!=null){try{ac.release();}catch(Exception ignored){}ac=null;}toast("Аудио недоступно — запись видео без звука");}
            }
            output=new Output(file,replay?new ReplayBuffer(dir,RecorderPrefs.seconds(this)):null,ac!=null);
            display=projection.createVirtualDisplay("AXIOM Recorder",video.w,video.h,dpi,DisplayManager.VIRTUAL_DISPLAY_FLAG_AUTO_MIRROR,video.surface,null,main);if(display==null)throw new IOException("Virtual display unavailable");
            state=replay?3:2;long audioStart=System.nanoTime()/1000L;long samples=0;byte[] pcmBuf=new byte[4096];int buffered=0;long lastDisk=0;
            while(!stopping){
                drain(video.codec,0,output);
                if(ac!=null){if(buffered==0){int n=audio.read(pcmBuf,0,pcmBuf.length,AudioRecord.READ_NON_BLOCKING);if(n>0)buffered=n;}
                    if(buffered>0){int idx=ac.dequeueInputBuffer(0);if(idx>=0){ByteBuffer b=ac.getInputBuffer(idx);b.clear();int n=Math.min(buffered,b.remaining())&~1;b.put(pcmBuf,0,n);ac.queueInputBuffer(idx,0,n,audioStart+samples*1000000L/rate,0);samples+=n/2;buffered-=n;if(buffered>0)System.arraycopy(pcmBuf,n,pcmBuf,0,buffered);}}
                    drain(ac,1,output);
                }
                long now=SystemClock.elapsedRealtime();if(now-lastDisk>2000){lastDisk=now;if(dir.getUsableSpace()<50L*1024*1024+(replay?2*bufferSize(dir):file.length())){toast("Мало места — запись остановлена");break;}}
                SystemClock.sleep(5);
            }
            state=4;if(display!=null){display.release();display=null;}try{video.codec.signalEndOfInputStream();}catch(Exception ignored){}long end=SystemClock.elapsedRealtime()+750;while(SystemClock.elapsedRealtime()<end){drain(video.codec,0,output);if(ac!=null)drain(ac,1,output);SystemClock.sleep(5);}
            if(output.finish()){try{GallerySaver.save(this,file,replay);toast("Видео сохранено в галерею • DCIM/AXIOM");}catch(IOException e){keep=true;File recover=new File(getExternalFilesDir(null),"AXIOM_recovery_"+System.currentTimeMillis()+".mp4");if(file.renameTo(recover))keep=false;toast("Не удалось сохранить в галерею. Резерв: "+(keep?file.getAbsolutePath():recover.getAbsolutePath()));}}else toast("Нет записанных кадров");
        }catch(Exception e){Log.e("AXIOMRecorder","Capture",e);toast("Ошибка записи: "+(e.getMessage()==null?e.getClass().getSimpleName():e.getMessage()));}
        finally{if(display!=null){display.release();display=null;}if(audio!=null){try{audio.stop();}catch(Exception ignored){}audio.release();}if(ac!=null){try{ac.stop();}catch(Exception ignored){}ac.release();}if(video!=null){try{video.codec.stop();}catch(Exception ignored){}video.codec.release();video.surface.release();}if(output!=null)output.close();if(file!=null&&!keep)file.delete();if(dir!=null&&!keep)dir.delete();main.post(this::finishService);}
    }
}
