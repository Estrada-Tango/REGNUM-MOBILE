package com.multirium.mobile.gui.hud

import android.content.Context
import android.graphics.*
import android.graphics.drawable.Drawable
import android.os.SystemClock
import android.view.View
import com.multirium.mobile.R
import com.multirium.mobile.core.Samp
import com.multirium.mobile.gui.main_menu.MenuMap
import org.json.JSONObject
import kotlin.math.*

/** UI-thread catalogue shared by the pause map and both HUD styles. */
object HudLegendStore {
    data class Point(val id:Int,val cat:Int,val x:Float,val y:Float,val z:Float,val name:String)
    data class Category(val icon:String,val tint:Int,val priority:Int)
    val disabled=mutableSetOf<Int>()
    var points:List<Point> = emptyList(); private set
    lateinit var categories:List<Category>; private set
    private var initialized=false
    private var fallback:List<Point> = emptyList()
    private var lastRequest=-10000L
    private var sequence=1000000
    private var pending=0
    private var started=false
    private val stage=LinkedHashMap<Int,Point>()
    fun initialize(ctx:Context){
        if(initialized)return
        val cfg=ctx.assets.open("map-legend.json").bufferedReader(Charsets.UTF_8).use{JSONObject(it.readText())}
        val cats=cfg.getJSONArray("categories")
        categories=List(cats.length()){i->val j=cats.getJSONObject(i);if(!j.optBoolean("defaultVisible",true))disabled.add(j.getInt("id"));Category(j.getString("icon"),j.optString("tint").takeIf{it.isNotEmpty()}?.let{Color.parseColor(it)}?:0,j.getInt("priority"))}
        val a=cfg.getJSONArray("staticPoints")
        points=List(a.length()){i->val p=a.getJSONObject(i);Point(p.getInt("id"),p.getInt("category"),p.getDouble("x").toFloat(),p.getDouble("y").toFloat(),p.getDouble("z").toFloat(),p.getString("name"))}.sortedByDescending{categories[it.cat].priority}
        fallback=points;initialized=true
    }
    fun publish(value:List<Point>){val sorted=value.sortedWith(compareByDescending<Point>{categories[it.cat].priority}.thenBy{it.id});if(sorted!=points)points=sorted}
    @JvmStatic fun reset(){points=fallback;pending=0;started=false;stage.clear();lastRequest=-10000L}
    fun delayBeforeMapRequest()=(2500L-(SystemClock.uptimeMillis()-lastRequest)).coerceAtLeast(0L)
    fun noteMapRequest(){lastRequest=SystemClock.uptimeMillis();pending=0;started=false;stage.clear()}
    private external fun requestOnGameThread(q:Int)
    fun poll(){
        if(!initialized||MenuMap.isOpen())return
        val now=SystemClock.uptimeMillis()
        if(now-lastRequest<8000)return
        lastRequest=now;sequence=1000001+(sequence-1000000)%999999;pending=sequence;started=false;stage.clear()
        requestOnGameThread(pending)
    }
    fun receive(j:JSONObject){
        if(!initialized||pending==0||j.optInt("q")!=pending)return
        when(j.optInt("kind",-1)){
            0->{stage.clear();started=true}
            1->if(started)for(line in j.optString("rows").lineSequence()){
                val a=line.split('\t',limit=6);if(a.size!=6)continue
                val id=a[0].toIntOrNull()?:continue;val cat=a[1].toIntOrNull()?:continue
                val x=(a[2].toIntOrNull()?:continue)/10f;val y=(a[3].toIntOrNull()?:continue)/10f;val z=(a[4].toIntOrNull()?:continue)/10f
                if(id>0&&cat in 1..30&&abs(x)<=3000&&abs(y)<=3000&&abs(z)<=10000&&stage.size<4096)stage[id]=Point(id,cat,x,y,z,a[5].take(96))
            }
            2->{if(started&&j.optInt("ok",0)==1&&j.optInt("count",-1)==stage.size)publish(stage.values.toList());pending=0;started=false;stage.clear()}
        }
    }
    fun iconName(p:Point):String{
        if(p.cat !in 13..15)return categories[p.cat].icon
        val id=when{p.id>=26000->p.id-20000;p.id>=16000->p.id-10000;else->p.id}
        val kind=when(id){in 6000..6999->"apartment";8000->"tower";else->"house"}
        val state=when(p.cat){13->"sale";14->"other";else->"own"}
        return "map_icon_v99_${kind}_$state"
    }
}

/** Preserve the fractional screen position of world-projected markers. */
fun drawMapDrawable(c:Canvas,d:Drawable,x:Float,y:Float,r:Float){
    val save=c.save()
    c.translate(x,y)
    val n=r.roundToInt().coerceAtLeast(1)
    d.setBounds(-n,-n,n,n)
    d.draw(c)
    c.restoreToCount(save)
}

fun drawPlayerArrow(c:Canvas,paint:Paint,x:Float,y:Float,dx:Float,dy:Float,r:Float){
    if(!x.isFinite()||!y.isFinite()||!dx.isFinite()||!dy.isFinite())return
    val angle=if(abs(dx)+abs(dy)>.00001f)atan2(dy,dx)*180f/PI.toFloat()+90f else 0f
    c.save();c.translate(x,y);c.rotate(angle)
    val p=Path().apply{moveTo(0f,-r*1.20f);quadTo(r*.12f,-r*1.29f,r*.23f,-r*.99f);lineTo(r*.86f,r*.77f);quadTo(r*.96f,r*1.04f,r*.67f,r*.92f);lineTo(0f,r*.49f);lineTo(-r*.67f,r*.92f);quadTo(-r*.96f,r*1.04f,-r*.86f,r*.77f);lineTo(-r*.23f,-r*.99f);quadTo(-r*.12f,-r*1.29f,0f,-r*1.20f);close()}
    paint.pathEffect=null;paint.shader=null;paint.style=Paint.Style.STROKE;paint.strokeJoin=Paint.Join.ROUND;paint.strokeWidth=max(1.2f,r*.13f);paint.color=0xff4a3921.toInt();c.drawPath(p,paint)
    paint.style=Paint.Style.FILL;paint.shader=LinearGradient(-r,0f,r,0f,0xffffd66b.toInt(),0xffffe8a7.toInt(),Shader.TileMode.CLAMP);c.drawPath(p,paint);paint.shader=null
    c.restore()
}

/** Non-touchable overlay over actual movable radar. Points are always world coordinates. */
class HudMapOverlay(ctx:Context):View(ctx){
    private external fun nativeSnapshot():FloatArray
    private external fun nativeTargetSnapshot():FloatArray
    private external fun nativeCustomPointer():Boolean
    private external fun nativeCatalogue(points:FloatArray)
    private var lastCatalogue:List<HudLegendStore.Point>?=null
    private val bounds=RectF()
    private val paint=Paint(Paint.ANTI_ALIAS_FLAG)
    private val clip=Path()
    private val route=Path()
    private val cache=HashMap<String,Drawable>()
    private val occupied=ArrayList<Pair<Float,Float>>()
    private val targetPaint=Paint(Paint.ANTI_ALIAS_FLAG).apply{typeface=ctx.resources.getFont(R.font.din_pro_bold);textAlign=Paint.Align.CENTER}
    private var targetId=Int.MIN_VALUE
    private var targetSince=0L
    private var targetX=0f
    private var targetY=0f
    private var targetWorldX=Float.NaN
    private var targetWorldY=Float.NaN
    private var targetFrameAt=0L
    private fun resetTargetVisual(){targetId=Int.MIN_VALUE;targetFrameAt=0L}

    private fun drawTarget(c:Canvas){
        val v=nativeTargetSnapshot()
        if(v.size!=7||v.any{!it.isFinite()}||v[2]<=3f){resetTargetVisual();return}
        val id=v[3].toInt()
        val now=SystemClock.uptimeMillis()
        if(targetId!=id||targetWorldX!=v[4]||targetWorldY!=v[5]){targetId=id;targetSince=now;targetFrameAt=0L;targetWorldX=v[4];targetWorldY=v[5]}
        val alpha=((now-targetSince)/180f).coerceIn(0f,1f)
        val p=HudLegendStore.points.firstOrNull{it.id==id}?:if(id>0)HudLegendStore.points.firstOrNull{hypot(it.x-v[4],it.y-v[5])<2f} else null
        val name=p?.let{HudLegendStore.iconName(it)}?:"map_icon_v105_pin"
        val key="target:$name:${p?.cat?:0}"
        val d=cache.getOrPut(key){val res=context.resources.getIdentifier(name,"drawable",context.packageName);context.getDrawable(if(res!=0)res else R.drawable.map_icon_v105_pin)!!.mutate().apply{if(p!=null&&p.cat !in 13..15&&HudLegendStore.categories[p.cat].tint!=0)setTint(HudLegendStore.categories[p.cat].tint)}}
        val rawX=(v[0]*width).coerceIn(width*.09f,width*.91f)
        val rawY=(v[1]*height).coerceIn(height*.14f,height*.84f)
        val delta=hypot(rawX-targetX,rawY-targetY)
        // Damp only small projection noise; large camera movements snap immediately.
        if(targetFrameAt==0L||now-targetFrameAt>100L||delta>height*.012f){targetX=rawX;targetY=rawY}
        else if(now>targetFrameAt){val a=1f-exp(-(now-targetFrameAt).toFloat()/22f);targetX+=(rawX-targetX)*a;targetY+=(rawY-targetY)*a}
        targetFrameAt=now
        val x=targetX;val y=targetY
        val size=(height*.032f).coerceAtLeast(12f)
        d.alpha=(alpha*255).roundToInt();drawMapDrawable(c,d,x,y-size*.25f,size)
        targetPaint.textSize=height*.027f;targetPaint.style=Paint.Style.STROKE;targetPaint.strokeWidth=max(2f,height*.0035f);targetPaint.strokeJoin=Paint.Join.ROUND;targetPaint.color=0xff12171c.toInt();targetPaint.alpha=(alpha*235).roundToInt()
        val text="${v[2].roundToInt()} м";val baseline=y+size*1.45f+targetPaint.textSize*.5f
        c.drawText(text,x,baseline,targetPaint);targetPaint.style=Paint.Style.FILL;targetPaint.color=Color.WHITE;targetPaint.alpha=(alpha*255).roundToInt();c.drawText(text,x,baseline,targetPaint)
    }
    init{HudLegendStore.initialize(ctx);isClickable=false;isFocusable=false;importantForAccessibility=IMPORTANT_FOR_ACCESSIBILITY_NO}
    fun setBounds(l:Float,t:Float,r:Float,b:Float){bounds.set(l,t,r,b);invalidate()}
    override fun onDraw(c:Canvas){
        super.onDraw(c)
        if(!isShown||MenuMap.isOpen()||parent.let{(it as? View)?.alpha==0f}){resetTargetVisual();postInvalidateDelayed(100);return}
        drawTarget(c)
        if(bounds.isEmpty){postInvalidateDelayed(100);return}
        val s=nativeSnapshot()
        if(s.size<13||s.any{!it.isFinite()}){postInvalidateDelayed(100);return}
        HudLegendStore.poll()
        if(lastCatalogue!==HudLegendStore.points){lastCatalogue=HudLegendStore.points;nativeCatalogue(HudLegendStore.points.flatMap{listOf(it.x,it.y)}.toFloatArray())}
        val cx=bounds.centerX();val cy=bounds.centerY();val radius=min(bounds.width(),bounds.height())*.5f
        if(radius<4f){postInvalidateDelayed(100);return}
        fun px(x:Float,y:Float)=cx+radius*(s[2]+(x-s[0])*s[4]+(y-s[1])*s[6])
        fun py(x:Float,y:Float)=cy-radius*(s[3]+(x-s[0])*s[5]+(y-s[1])*s[7])
        val ox=px(s[0],s[1]);val oy=py(s[0],s[1])
        clip.reset();clip.addCircle(cx,cy,radius,Path.Direction.CW);c.save();c.clipPath(clip)
        val size=(radius*.10f).coerceIn(5f,15f);occupied.clear()
        for(p in HudLegendStore.points){
            if(p.cat in HudLegendStore.disabled)continue
            val x=px(p.x,p.y);val y=py(p.x,p.y)
            if(hypot(x-cx,y-cy)>radius-size||hypot(x-ox,y-oy)<size*1.65f||occupied.any{hypot(it.first-x,it.second-y)<size*2.15f})continue
            val name=HudLegendStore.iconName(p)
            val d=cache.getOrPut(name){val id=context.resources.getIdentifier(name,"drawable",context.packageName);(context.getDrawable(if(id!=0)id else R.drawable.map_icon_v97_task)!!).mutate().apply{if(p.cat !in 13..15&&HudLegendStore.categories[p.cat].tint!=0)setTint(HudLegendStore.categories[p.cat].tint)}}
            drawMapDrawable(c,d,x,y,size);occupied.add(x to y)
        }
        if(s[10]>0f && s.size>=17){
            route.reset();route.moveTo(ox,oy)
            var i=13;while(i+1<s.size){route.lineTo(px(s[i],s[i+1]),py(s[i],s[i+1]));i+=2}
            route.lineTo(px(s[11],s[12]),py(s[11],s[12]))
            paint.style=Paint.Style.STROKE;paint.strokeCap=Paint.Cap.ROUND;paint.strokeJoin=Paint.Join.ROUND
            val line=(radius*.045f).coerceIn(2f,6f);paint.pathEffect=null
            paint.color=0xff291c20.toInt();paint.strokeWidth=line+2;c.drawPath(route,paint)
            paint.color=0xfff12d45.toInt();paint.strokeWidth=line;c.drawPath(route,paint);paint.pathEffect=null
        }
        if(nativeCustomPointer())drawPlayerArrow(c,paint,ox,oy,s[4]*s[8]+s[6]*s[9],-(s[5]*s[8]+s[7]*s[9]),(radius*.13f).coerceIn(7f,17f))
        c.restore();postInvalidateOnAnimation()
    }
}
