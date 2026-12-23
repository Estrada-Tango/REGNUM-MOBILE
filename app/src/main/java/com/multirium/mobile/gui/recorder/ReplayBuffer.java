package com.multirium.mobile.gui.recorder;
import android.media.MediaCodec;
import android.media.MediaFormat;
import android.media.MediaMuxer;
import java.io.*;
import java.nio.ByteBuffer;
import java.util.ArrayDeque;
/** GOP-indexed, disk-backed rolling buffer. Only complete keyframe-starting chunks are retained. */
final class ReplayBuffer implements Closeable {
    static final class Chunk { final File file; final long start; Chunk(File f,long p){file=f;start=p;} }
    final File dir; final long window; final ArrayDeque<Chunk> chunks=new ArrayDeque<>();
    DataOutputStream out; long lastVideo=-1; long nextId;
    ReplayBuffer(File d,int seconds){dir=d;window=seconds*1000000L;}
    void append(int track,byte[] data,long pts,int flags)throws IOException{
        if(track==0){lastVideo=pts;if((flags&MediaCodec.BUFFER_FLAG_KEY_FRAME)!=0){
            if(out!=null)out.close();File f=new File(dir,"gop_"+(nextId++)+".bin");out=new DataOutputStream(new BufferedOutputStream(new FileOutputStream(f)));chunks.addLast(new Chunk(f,pts));
            while(chunks.size()>1){java.util.Iterator<Chunk> it=chunks.iterator();it.next();Chunk next=it.next();if(next.start>pts-window)break;chunks.removeFirst().file.delete();}
        }}
        if(out==null||pts<chunks.getFirst().start)return;
        out.writeByte(track);out.writeLong(pts);out.writeInt(flags);out.writeInt(data.length);out.write(data);
    }
    boolean export(File dst,MediaFormat video,MediaFormat audio)throws IOException{
        if(out!=null){out.close();out=null;}if(chunks.isEmpty()||video==null)return false;
        long base=chunks.getFirst().start;long[] last={-1,-1};MediaMuxer mux=new MediaMuxer(dst.getAbsolutePath(),MediaMuxer.OutputFormat.MUXER_OUTPUT_MPEG_4);
        boolean started=false;int count=0;
        try{int v=mux.addTrack(video);int a=audio==null?-1:mux.addTrack(audio);mux.start();started=true;
            for(Chunk c:chunks)try(DataInputStream in=new DataInputStream(new BufferedInputStream(new FileInputStream(c.file)))){
                while(true){int t=in.read();if(t<0)break;long p=in.readLong()-base;int flags=in.readInt();int len=in.readInt();if(len<0||len>32*1024*1024)throw new IOException("Bad replay packet");byte[] b=new byte[len];in.readFully(b);
                    if(p<0||p<=last[t]||(t==1&&a<0))continue;MediaCodec.BufferInfo info=new MediaCodec.BufferInfo();info.set(0,len,p,flags);mux.writeSampleData(t==0?v:a,ByteBuffer.wrap(b),info);last[t]=p;if(t==0)count++;
                }}
            mux.stop();started=false;return count>0;
        }finally{if(started)try{mux.stop();}catch(Exception ignored){}mux.release();}
    }
    @Override public void close(){if(out!=null)try{out.close();}catch(IOException ignored){}out=null;for(Chunk c:chunks)c.file.delete();chunks.clear();}
}
