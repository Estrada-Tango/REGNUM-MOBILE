package com.multirium.mobile.gui.dialogs

import android.content.Context
import android.graphics.Color
import android.graphics.Typeface
import android.graphics.drawable.GradientDrawable
import android.util.TypedValue
import android.view.Gravity
import android.view.View
import android.widget.FrameLayout
import android.widget.ImageView
import android.widget.TextView
import com.multirium.mobile.R
import com.multirium.mobile.gui.network.ModelPreview
import kotlin.math.min
import kotlin.math.roundToInt

/** Local fitting-room screen. Uses the exact shop navigation art, not a shop session. */
internal class RegistrationClothesView(context:Context, private val sex:Int, private val models:List<Int>, initial:Int,
    private val onSelect:(Int)->Unit, private val onBack:()->Unit, private val onConfirm:()->Unit):FrameLayout(context){
    private var index=initial.coerceIn(models.indices)
    private var scale=1f
    private val canvas=FrameLayout(context)
    private var figure:FrameLayout?=null
    private var previous:ImageView?=null
    private var next:ImageView?=null
    private var title:TextView?=null
    private var statusText:TextView?=null
    private var confirm:FrameLayout?=null
    private var previewState=0
    private var hadLive=false
    private var requestedAt=android.os.SystemClock.uptimeMillis()
    private val poll=object:Runnable{override fun run(){if(!isAttachedToWindow)return;updateStatus();postDelayed(this,150)}}
    init {
        isClickable=true
        setBackgroundColor(0x23000000)
        addView(canvas,LayoutParams(1,1,Gravity.CENTER))
        RegistrationSceneBridge.select(sex,models[index])
    }
    private fun px(v:Int)=(v*scale).roundToInt().coerceAtLeast(1)
    private fun put(parent:FrameLayout,v:View,x:Int,y:Int,w:Int,h:Int){parent.addView(v,LayoutParams(px(w),px(h)).apply{leftMargin=(x*scale).roundToInt();topMargin=(y*scale).roundToInt()})}
    private fun text(value:String,size:Int,bold:Boolean=false)=TextView(context).apply {
        this.text=value;setTextColor(Color.WHITE);setTextSize(TypedValue.COMPLEX_UNIT_PX,px(size).toFloat());gravity=Gravity.CENTER;includeFontPadding=false
        typeface=if(bold)Typeface.DEFAULT_BOLD else Typeface.DEFAULT
    }
    private fun rounded(color:Int,radius:Int)=GradientDrawable().apply{setColor(color);cornerRadius=px(radius).toFloat()}
    private fun image(parent:FrameLayout,res:Int,x:Int,y:Int,w:Int,h:Int)=ImageView(context).apply{setImageResource(res);scaleType=ImageView.ScaleType.FIT_XY;put(parent,this,x,y,w,h)}
    private fun button(res:Int,desc:String,x:Int,y:Int,w:Int,h:Int,fn:()->Unit)=image(canvas,res,x,y,w,h).apply{contentDescription=desc;isFocusable=true;setOnClickListener{fn()}}
    private var measuredW=0
    private var measuredH=0
    override fun onMeasure(widthMeasureSpec:Int,heightMeasureSpec:Int){
        val w=MeasureSpec.getSize(widthMeasureSpec);val h=MeasureSpec.getSize(heightMeasureSpec)
        if(w>0&&h>0&&(w!=measuredW||h!=measuredH)){
            measuredW=w;measuredH=h;scale=min(w/1536f,h/674f)
            canvas.layoutParams=LayoutParams(px(1536),px(674),Gravity.CENTER);render()
        }
        super.onMeasure(widthMeasureSpec,heightMeasureSpec)
    }
    override fun onAttachedToWindow(){super.onAttachedToWindow();post(poll)}
    override fun onDetachedFromWindow(){removeCallbacks(poll);super.onDetachedFromWindow()}
    private fun render(){
        canvas.removeAllViews()
        figure=FrameLayout(context).also{put(canvas,it,538,35,460,470)}
        statusText=text("",20).apply{background=rounded(0x961d1d1d.toInt(),18);visibility=View.GONE};put(canvas,statusText!!,528,455,480,40)
        button(R.drawable.lr_autoshop_exit_button,"Назад",1375,60,100,100,onBack)
        previous=button(R.drawable.lr_autoshop_left_button,"Предыдущая одежда",61,515,100,100){select(index-1)}
        next=button(R.drawable.lr_autoshop_right_button,"Следующая одежда",191,515,100,100){select(index+1)}
        title=text("",23).apply{background=rounded(0x961d1d1d.toInt(),49)}
        put(canvas,title!!,583,515,370,98)
        val start=FrameLayout(context).apply{contentDescription="Начать игру";isFocusable=true;isClickable=true;setOnClickListener{if(previewState!=0)onConfirm()}}
        put(canvas,start,1216,513,260,100)
        confirm=start
        image(start,R.drawable.lr_autoshop_buy_button_bg,0,0,260,100)
        put(start,text("Выбрать",16).apply{gravity=Gravity.START or Gravity.CENTER_VERTICAL},28,21,140,22)
        put(start,text("Начать игру",21,true).apply{gravity=Gravity.START or Gravity.CENTER_VERTICAL},28,43,153,34)
        refresh()
    }
    private fun select(i:Int){if(i !in models.indices || i==index)return;index=i;onSelect(i);requestedAt=android.os.SystemClock.uptimeMillis();RegistrationSceneBridge.select(sex,models[index]);refresh()}
    private fun refresh(){
        previous?.apply{isEnabled=index>0;alpha=if(isEnabled)1f else .4f}
        next?.apply{isEnabled=index<models.lastIndex;alpha=if(isEnabled)1f else .4f}
        title?.text="Одежда  ${index+1} / ${models.size}"
        previewState=0;figure?.removeAllViews();updateStatus()
    }
    private fun updateStatus(){
        val nativeState=RegistrationSceneBridge.status(sex,models[index])
        val state=if(nativeState==0&&android.os.SystemClock.uptimeMillis()-requestedAt>12000)-1 else nativeState
        if(state!=previewState){
            previewState=state
            if(state==1)hadLive=true else if(state<0)hadLive=false
            figure?.removeAllViews()
            if(state<0)figure?.addView(ModelPreview.authHero(context,models[index]),LayoutParams(-1,-1))
        }
        setBackgroundColor(if(state==1||(state==0&&hadLive))0x23000000 else 0xff17171b.toInt())
        statusText?.apply{visibility=if(state==1)View.GONE else View.VISIBLE;text=if(state<0)"Резервное превью" else "Загрузка одежды…"}
        confirm?.apply{isEnabled=state!=0;alpha=if(isEnabled)1f else .45f}
    }
}
