package com.multirium.mobile.gui.dialogs

import android.content.Context
import android.graphics.*
import android.view.View
import kotlin.math.min

/** Canvas decorations are local to server authorization. No game rendering or network changes. */
internal class AuthBackdrop(context:Context, private val face:Typeface):View(context){
    private val p=Paint(Paint.ANTI_ALIAS_FLAG)
    override fun onDraw(canvas:Canvas){
        val w=width.toFloat();val h=height.toFloat();if(w<=0||h<=0)return
        val s=min(w/1822f,h/800f)
        p.alpha=255
        p.shader=LinearGradient(0f,0f,w,h,intArrayOf(0xff16161b.toInt(),0xff212126.toInt(),0xff111115.toInt()),null,Shader.TileMode.CLAMP);canvas.drawRect(0f,0f,w,h,p)
        p.shader=RadialGradient(w*.25f,h*.89f,h*.58f,intArrayOf(0xff55351d.toInt(),0x00392316),null,Shader.TileMode.CLAMP);canvas.drawRect(0f,0f,w,h,p)
        p.shader=null;p.color=0x0bffffff
        val slash=Path().apply{moveTo(w*.14f,0f);lineTo(w*.39f,0f);lineTo(w*.06f,h);lineTo(0f,h);lineTo(0f,h*.52f);close()};canvas.drawPath(slash,p);p.alpha=255
        fun corner(top:Boolean){val c=Path().apply{if(top){moveTo(0f,0f);lineTo(112*s,0f);lineTo(0f,157*s)}else{moveTo(w,h);lineTo(w-105*s,h);lineTo(w,h-150*s)};close()};p.shader=LinearGradient(if(top)0f else w,if(top)0f else h,if(top)140*s else w-140*s,if(top)180*s else h-180*s,intArrayOf(0xffb56b25.toInt(),0x123e2715),null,Shader.TileMode.CLAMP);canvas.drawPath(c,p);p.shader=null}
        corner(true);corner(false)
        p.typeface=face;p.textSize=235*s;p.color=0x09ffffff;canvas.drawText("AXIOM",-26*s,h-40*s,p)
        val x=66*s;val y=83*s;p.color=0xfff5f4f4.toInt();p.textSize=53*s;p.typeface=Typeface.create(face,Typeface.BOLD_ITALIC);canvas.drawText("AXIOM",x,y,p)
        val logoW=p.measureText("AXIOM");p.style=Paint.Style.STROKE;p.strokeWidth=4*s;p.strokeCap=Paint.Cap.ROUND;p.color=0xffffb137.toInt();canvas.drawArc(RectF(x+logoW*.59f,25*s,x+logoW,63*s),200f,143f,false,p);p.style=Paint.Style.FILL
        p.color=0xff77747e.toInt();canvas.drawRect(x+logoW+24*s,48*s,x+logoW+25*s,83*s,p)
        p.textSize=17*s;p.typeface=face;p.color=0xffa7a4ae.toInt();canvas.drawText("МУЛЬТИПЛЕЕРНЫЙ",x+logoW+40*s,61*s,p);canvas.drawText("ПРОЕКТ",x+logoW+40*s,82*s,p)
    }
}
internal class AuthPodium(context:Context):View(context){
    private val p=Paint(Paint.ANTI_ALIAS_FLAG)
    override fun onDraw(c:Canvas){val w=width.toFloat();val h=height.toFloat();if(w<=0||h<=0)return
        val x=w/2;val y=h*.86f;val rx=w*.46f;val ry=h*.047f
        p.shader=RadialGradient(x,y,rx,intArrayOf(0x75ff9a27,0x24ffad35,0x00ff9a27),null,Shader.TileMode.CLAMP);c.drawRect(0f,y-rx,w,h,p);p.shader=null
        val oval=RectF(x-rx,y-ry,x+rx,y+ry);p.color=0x80342920.toInt();c.drawOval(oval,p)
        p.style=Paint.Style.STROKE
        for(i in 10 downTo 1){p.strokeWidth=(i*rx*.012f).coerceAtLeast(1f);p.color=Color.argb(8+(10-i)*2,255,158,36);c.drawOval(oval,p)}
        p.strokeWidth=(rx*.018f).coerceAtLeast(1f);p.color=0xffffbd53.toInt();c.drawOval(oval,p);p.style=Paint.Style.FILL
        p.shader=LinearGradient(0f,y,0f,h,intArrayOf(0x29ffa13a,0x00ffa13a),null,Shader.TileMode.CLAMP);c.drawOval(RectF(x-rx,y,x+rx,h*.99f),p);p.shader=null
    }
}
internal class AuthIcon(context:Context,var glyph:String,private val tint:Int):View(context){
    private val p=Paint(Paint.ANTI_ALIAS_FLAG).apply{style=Paint.Style.STROKE;strokeWidth=1.7f;strokeCap=Paint.Cap.ROUND;strokeJoin=Paint.Join.ROUND}
    override fun onDraw(c:Canvas){val size=min(width,height)*.72f;if(size<=0)return;c.save();c.translate((width-size)/2,(height-size)/2);c.scale(size/24,size/24);p.color=tint
        fun line(x:Float,y:Float,x2:Float,y2:Float)=c.drawLine(x,y,x2,y2,p)
        when(glyph){
            "lock"->{c.drawRoundRect(4f,10f,20f,22f,2f,2f,p);c.drawArc(7f,2f,17f,15f,180f,180f,false,p);line(7f,8f,7f,10f);line(17f,8f,17f,10f);c.drawCircle(12f,15f,1f,p);line(12f,16f,12f,18f)}
            "person"->{c.drawCircle(12f,6f,4f,p);c.drawRoundRect(4f,13f,20f,22f,4f,4f,p)}
            "shirt"->{val path=Path().apply{moveTo(9f,3f);lineTo(3f,6f);lineTo(1f,11f);lineTo(6f,13f);lineTo(6f,22f);lineTo(18f,22f);lineTo(18f,13f);lineTo(23f,11f);lineTo(21f,6f);lineTo(15f,3f);quadTo(12f,9f,9f,3f);close()};c.drawPath(path,p)}
            "check"->{c.drawCircle(12f,12f,10f,p);line(7f,12f,10f,15f);line(10f,15f,17f,8f)}
            else->{val path=Path().apply{moveTo(1f,12f);quadTo(12f,-2f,23f,12f);quadTo(12f,26f,1f,12f);close()};c.drawPath(path,p);c.drawCircle(12f,12f,3.5f,p);if(glyph=="eye-off")line(2f,2f,22f,22f)}
        };c.restore()
    }
}
