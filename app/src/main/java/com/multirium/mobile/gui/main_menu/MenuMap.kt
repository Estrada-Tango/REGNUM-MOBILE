package com.multirium.mobile.gui.main_menu

import android.graphics.*
import com.multirium.mobile.gui.hud.HudLegendStore
import com.multirium.mobile.gui.hud.drawPlayerArrow
import com.multirium.mobile.gui.hud.drawMapDrawable
import android.graphics.drawable.GradientDrawable
import android.graphics.drawable.Drawable
import android.os.SystemClock
import android.util.Log
import android.view.*
import android.widget.*
import androidx.constraintlayout.widget.ConstraintLayout
import com.multirium.mobile.R
import com.multirium.mobile.core.Samp
import com.multirium.mobile.gui.NativeGui
import com.multirium.mobile.databinding.MenuMapLayoutBinding
import org.json.JSONObject
import kotlin.jvm.internal.Reflection
import kotlin.math.*

/** Full-screen overlay over the engine map; world coordinates remain server-owned. */
class MenuMap : NativeGui<MenuMapLayoutBinding>(Reflection.getOrCreateKotlinClass(
    MenuMapLayoutBinding::class.java), false, false, true, false) {
    private val bind = getBinding() as MenuMapLayoutBinding
    var exitCallback: (() -> Unit)? = null
    external fun toggleMap(toggle: Boolean)
    private external fun mapSnapshot(): FloatArray
    private external fun nativeCustomPointer():Boolean
    private external fun nativeRoadState():Int
    private external fun mapGesture(dx: Float, dy: Float, fx: Float, fy: Float, zoom: Float)
    private external fun mapGround(serial: Int, x: Float, y: Float)
    private external fun clearLegacyWaypoint()
    private external fun syncNativeCatalogue(points:FloatArray)
    private data class Category(val id:Int,val title:String,val icon:Int,val tint:Int,val minZoom:Float,val priority:Int,val order:Int,val defaultVisible:Boolean)
    private data class Point(val id: Int, val cat: Int, val x: Float, val y: Float, val z: Float, val name: String)
    private val ctx = Samp.activity
    private val config = ctx.assets.open("map-legend.json").bufferedReader(Charsets.UTF_8).use { JSONObject(it.readText()) }
    private val iconIds=HashMap<String,Int>()
    private fun iconId(name:String):Int = if(name.isEmpty())0 else iconIds.getOrPut(name){ctx.resources.getIdentifier(name,"drawable",ctx.packageName).takeIf{it!=0} ?: R.drawable.map_icon_v97_task}
    private val categories = config.getJSONArray("categories").let { a ->
        List(a.length()){ i -> val j=a.getJSONObject(i); Category(j.getInt("id"),j.getString("title"),iconId(j.getString("icon")),j.optString("tint").takeIf{it.isNotEmpty()}?.let{Color.parseColor(it)}?:0,j.getDouble("minZoom").toFloat(),j.getInt("priority"),j.getInt("order"),j.optBoolean("defaultVisible",true)) }.sortedBy{it.id}.also{require(it.map{c->c.id}==(0..30).toList())}
    }
    private val density=config.getJSONObject("density")
    private val wideScale=density.getDouble("wideScale").toFloat()
    private val closeScale=density.getDouble("closeScale").toFloat()
    private val wideCell=density.getDouble("wideCell").toFloat()
    private val closeCell=density.getDouble("closeCell").toFloat()
    private val defaultScale=density.optDouble("defaultScale",1100.0).toFloat()
    private val estateIcons=config.getJSONObject("estateIcons")
    private val disabled=HudLegendStore.disabled
    private val categoryOrder=categories.filter{it.id!=0}.sortedBy{it.order}.map{it.id}
    private val din = ctx.resources.getFont(R.font.din_pro_bold)
    private val visby = ctx.resources.getFont(R.font.visby_round_cf_extra_bold)
    private val cyan = 0xff33b5e5.toInt()
    private val yellow = 0xffffc400.toInt()
    private val dark = 0xdc101c22.toInt()
    private val overlay = FrameLayout(ctx)
    private val map = MapSurface()
    private val header = TextView(ctx)
    private val close = TextView(ctx)
    private val scroll = ListView(ctx)
    private data class LegendRow(val key: Long, val kind: Int, val cat: Int, val text: String, val point: Point? = null)
    private val legendRows = ArrayList<LegendRow>()
    private val legendAdapter = LegendAdapter()
    private var grouped: Map<Int,List<Point>> = emptyMap()
    private var visiblePoints: List<Point> = emptyList()
    private var expandedCategory = 0
    private var expandedAt = 0L
    private val info = LinearLayout(ctx)
    private val targetRow = LinearLayout(ctx)
    private val targetText = LinearLayout(ctx)
    private val targetIcon = ImageView(ctx)
    private var targetIconKey = -1
    private val title = TextView(ctx)
    private val distance = TextView(ctx)
    private val action = TextView(ctx)
    private val status = TextView(ctx)
    private val nearest = TextView(ctx)
    private val items = LinkedHashMap<Int, Point>()
    private val staging = LinkedHashMap<Int, Point>()
    private val images = HashMap<Int, Drawable>()
    private var snap = FloatArray(0)
    private var chosen: Point? = null
    private var teleportGround = 0
    private var teleportWaiting = 0
    private var lastTeleportAt = -2000L
    private var expanded = false
    private var closed = false
    private var catalogue = 0
    private var catalogStarted = false
    private var catalogDone = false
    private var catalogPending = false
    private var catalogFailures = 0
    private var catalogMessage = "Загрузка легенды…"
    private var routeMessageUntil = 0L
    private val refreshTask = object : Runnable {
        override fun run() {
            if(closed)return
            requestCatalogue()
            overlay.postDelayed(this,8000)
        }
    }
    private var waiting = 0
    private var waitingStop = false
    private var waitGround = 0
    private var groundSerial = 0
    private var activeBefore = false
    private var wasTracked = false
    private var accepted: Point? = null
    private var acceptedUntil = 0L
    private var frame = 0
    private var lastActionState = -1
    private var u = 1f

    companion object {
        private var current: MenuMap? = null
        private var serial = 0
        private fun next(): Int { serial = serial % 1000000 + 1; return serial }
        @JvmStatic fun receiveLegend(data: JSONObject) { Samp.activity.runOnUiThread { HudLegendStore.receive(data); current?.receive(data) } }
        @JvmStatic fun isOpen(): Boolean = current != null
        @JvmStatic fun back(): Boolean { val m=current ?: return false; m.destroy(); return true }
    }
    init {
        current = this
        HudLegendStore.initialize(ctx)
        for (i in 0 until bind.root.childCount) bind.root.getChildAt(i).visibility = View.GONE
        bind.root.addView(overlay, ConstraintLayout.LayoutParams(-1,-1).apply {topToTop=0;bottomToBottom=0;startToStart=0;endToEnd=0})
        overlay.addView(map, FrameLayout.LayoutParams(-1,-1))
        scroll.adapter=legendAdapter; scroll.visibility=View.GONE
        scroll.divider=null; scroll.dividerHeight=0; scroll.isVerticalScrollBarEnabled=true
        scroll.isScrollbarFadingEnabled=false; scroll.cacheColorHint=Color.TRANSPARENT
        scroll.setSelector(android.R.color.transparent);scroll.verticalScrollbarPosition=View.SCROLLBAR_POSITION_LEFT
        scroll.scrollBarStyle=View.SCROLLBARS_INSIDE_INSET
        if(android.os.Build.VERSION.SDK_INT>=29){scroll.verticalScrollbarThumbDrawable=ctx.getDrawable(R.drawable.menu_map_scroll_thumb);scroll.verticalScrollbarTrackDrawable=ctx.getDrawable(R.drawable.menu_map_scroll_track)}
        info.orientation=LinearLayout.VERTICAL; info.visibility=View.GONE
        targetRow.orientation=LinearLayout.HORIZONTAL;targetRow.gravity=Gravity.CENTER_VERTICAL
        targetText.orientation=LinearLayout.VERTICAL;targetText.gravity=Gravity.CENTER_VERTICAL
        targetText.addView(title);targetText.addView(distance);targetRow.addView(targetIcon);targetRow.addView(targetText)
        info.addView(targetRow);info.addView(action)
        listOf(header,close,scroll,info,nearest).forEach { overlay.addView(it) }
        nearest.visibility=View.GONE
        header.setOnClickListener { toggleLegend() }
        close.setOnClickListener { destroy() }
        action.setOnClickListener { track() }
        status.setOnClickListener { requestCatalogue() }
        nearest.setOnClickListener { if(valid()&&snap[5]>0f)visiblePoints.minByOrNull{(it.x-snap[3]).pow(2)+(it.y-snap[4]).pow(2)}?.let { select(it); centerOn(it) } }
        overlay.addOnLayoutChangeListener { _,l,t,r,b,ol,ot,orr,ob -> if(r-l!=orr-ol||b-t!=ob-ot) layoutUi(r-l,b-t) }
        toggleMap(true)
        // Static fallback is generated from the same server MapResolve coordinates.
        // A complete server snapshot replaces it atomically, including live ownership.
        val staticPoints=config.getJSONArray("staticPoints")
        for(i in 0 until staticPoints.length()){
            val p=staticPoints.getJSONObject(i);val cat=p.getInt("category");if(cat in 1..30&&cat !in 13..15){val id=p.getInt("id");items[id]=Point(id,cat,p.getDouble("x").toFloat(),p.getDouble("y").toFloat(),p.getDouble("z").toFloat(),p.getString("name"))}
        }
        HudLegendStore.points.forEach { items[it.id]=Point(it.id,it.cat,it.x,it.y,it.z,it.name) }
        grouped=items.values.groupBy{it.cat};updateVisiblePoints();refreshRows()
        syncNativeCatalogue(items.values.flatMap{listOf(it.x,it.y)}.toFloatArray())
        overlay.postDelayed({requestCatalogue()},HudLegendStore.delayBeforeMapRequest())
        overlay.postDelayed(refreshTask,8000)
    }
    private fun bg(color:Int, radius:Float=8f)=GradientDrawable().apply { setColor(color);cornerRadius=radius*u }
    private fun label(v:TextView,text:String,size:Float,color:Int=Color.WHITE){v.text=text;v.typeface=din;v.setTextSize(android.util.TypedValue.COMPLEX_UNIT_PX,size*u);v.setTextColor(color);v.gravity=Gravity.CENTER;v.includeFontPadding=false}
    private fun layoutUi(w:Int,h:Int) {
        if(w<=0||h<=0)return
        u=h/448f
        fun p(width:Int,height:Int,gravity:Int,x:Int,y:Int)=FrameLayout.LayoutParams((width*u).toInt(),(height*u).toInt(),gravity).apply{if(gravity and Gravity.RIGHT==Gravity.RIGHT)rightMargin=(x*u).toInt() else leftMargin=(x*u).toInt();if(gravity and Gravity.BOTTOM==Gravity.BOTTOM)bottomMargin=(y*u).toInt() else topMargin=(y*u).toInt()}
        header.layoutParams=p(167,43,Gravity.TOP or Gravity.LEFT,35,10);label(header,if(expanded)"⌃  Легенда" else "⌄  Легенда",22f);header.typeface=visby;header.background=null
        close.layoutParams=p(42,42,Gravity.TOP or Gravity.RIGHT,25,10);label(close,"×",32f);close.background=null
        scroll.layoutParams=p(310,365,Gravity.TOP or Gravity.LEFT,35,55);scroll.background=null;scroll.setPadding((8*u).toInt(),0,0,0);scroll.isVerticalScrollBarEnabled=true
        info.layoutParams=p(270,126,Gravity.BOTTOM or Gravity.RIGHT,25,20);info.background=null;info.setPadding(0,0,0,0)
        targetRow.layoutParams=LinearLayout.LayoutParams(-1,(70*u).toInt());targetRow.background=bg(0xb510161b.toInt(),7f);targetRow.setPadding((13*u).toInt(),0,(10*u).toInt(),0)
        targetIcon.layoutParams=LinearLayout.LayoutParams((42*u).toInt(),(42*u).toInt()).apply{rightMargin=(13*u).toInt()};targetIcon.scaleType=ImageView.ScaleType.FIT_CENTER
        targetText.layoutParams=LinearLayout.LayoutParams(0,-1,1f)
        title.layoutParams=LinearLayout.LayoutParams(-1,-2);title.maxLines=2;title.ellipsize=android.text.TextUtils.TruncateAt.END;label(title,"",17f);title.typeface=visby;title.gravity=Gravity.START or Gravity.CENTER_VERTICAL
        distance.layoutParams=LinearLayout.LayoutParams(-1,-2).apply{topMargin=(4*u).toInt()};label(distance,"",17f,yellow);distance.gravity=Gravity.START or Gravity.CENTER_VERTICAL
        action.layoutParams=LinearLayout.LayoutParams(-1,(46*u).toInt()).apply{topMargin=(9*u).toInt()};label(action,"Отслеживать",18f);action.typeface=visby;action.background=bg(0xff155975.toInt(),6f)
        nearest.layoutParams=p(133,32,Gravity.TOP or Gravity.RIGHT,80,15);label(nearest,"Ближайший",15f);nearest.background=bg(0x8810161b.toInt(),5f)
        lastActionState=-1;refreshRows(); updateInfo()
    }
    private fun toggleLegend(){
        expanded=!expanded
        nearest.visibility=if(expanded)View.VISIBLE else View.GONE
        header.text=if(expanded)"⌃  Легенда" else "⌄  Легенда"
        scroll.animate().cancel()
        if(expanded){scroll.visibility=View.VISIBLE;scroll.alpha=0f;scroll.translationX=-12*u;scroll.animate().alpha(1f).translationX(0f).setDuration(180).start()}
        else scroll.animate().alpha(0f).translationX(-12*u).setDuration(150).withEndAction{if(!expanded)scroll.visibility=View.GONE}.start()
    }
    private fun updateVisiblePoints(){
        HudLegendStore.publish(items.values.map{HudLegendStore.Point(it.id,it.cat,it.x,it.y,it.z,it.name)})
        visiblePoints=items.values.filter{it.cat !in disabled}.sortedWith(compareByDescending<Point>{categories[it.cat].priority}.thenBy{it.id})
        map.invalidate()
    }
    private fun toggleCategory(cat:Int){
        if(cat==0){if(disabled.isEmpty())disabled.addAll(1..30) else disabled.clear()}
        else if(!disabled.add(cat))disabled.remove(cat)
        if(chosen?.let{it.id>0&&it.cat in disabled}==true)select(null)
        updateVisiblePoints();refreshRows()
    }
    private fun expandCategory(cat:Int){expandedCategory=if(expandedCategory==cat)0 else cat;expandedAt=SystemClock.uptimeMillis();refreshRows()}
    private fun centerOn(p:Point){
        if(!valid()||map.height<=0||waiting!=0||waitGround!=0)return
        val h=map.height.toFloat(); val fx=map.width/(2f*h)
        val zoom=max(1f,(categories[p.cat].minZoom+120f)/(snap[2]*448f*2990f))
        mapGesture((fx-(snap[0]+p.x*snap[2]))*zoom,(.5f-(snap[1]-p.y*snap[2]))*zoom,fx,.5f,zoom)
    }
    private fun estateType(p:Point):Int {
        if(p.cat !in 13..15)return 0
        val id=when{p.id>=26000->p.id-20000;p.id>=16000->p.id-10000;else->p.id}
        return when(id){in 6000..6999->2;8000->3;else->1}
    }
    private fun estateTitle(type:Int)=when(type){1->"Дома";2->"Квартиры · подъезды";3->"Апартаменты · Москва-Сити";else->""}
    private fun pointIcon(p:Point):Int=when(estateType(p)){1->iconId(estateIcons.getString("house"));2->iconId(estateIcons.getString("apartment"));3->iconId(estateIcons.getString("tower"));else->categories[p.cat].icon}
    private fun markerDrawable(icon:Int,tint:Int):Drawable?=ctx.getDrawable(icon)?.mutate()?.apply{if(tint!=0&&!estateAssetIds.contains(icon))setTint(tint)}
    private val estateAssetIds by lazy { listOf("house","apartment","tower").flatMap{kind->listOf("sale","other","own").map{state->iconId("map_icon_v99_${kind}_$state")}}.toSet() }
    private fun estateStateIcon(p:Point):Int { val type=estateType(p);if(type==0)return pointIcon(p); val kind=when(type){1->"house";2->"apartment";else->"tower"};val state=when(p.cat){13->"sale";14->"other";else->"own"};return iconId("map_icon_v99_${kind}_$state") }
    private fun refreshRows(){
        val first=scroll.firstVisiblePosition
        val anchor=legendRows.getOrNull(first)?.key
        val offset=scroll.getChildAt(0)?.top?:0
        legendRows.clear()
        legendRows.add(LegendRow(-1,0,0,"Все объекты"))
        for(i in categoryOrder){
            val points=grouped[i].orEmpty(); if(points.isEmpty())continue
            val open=i==expandedCategory
            legendRows.add(LegendRow(-100L-i,1,i,categories[i].title))
            if(open){
                if(i in 13..15){
                    for(type in 1..3){val subset=points.filter{estateType(it)==type};if(subset.isEmpty())continue
                        legendRows.add(LegendRow(-1000L-i*10-type,2,i,estateTitle(type)))
                        subset.forEach{legendRows.add(LegendRow(it.id.toLong(),3,i,it.name,it))}
                    }
                }else points.forEach{legendRows.add(LegendRow(it.id.toLong(),3,i,it.name,it))}
            }
        }
        legendAdapter.notifyDataSetChanged()
        val position=anchor?.let{key->legendRows.indexOfFirst{it.key==key}}?:-1
        if(position>=0)scroll.setSelectionFromTop(position,offset)
    }
    private inner class LegendAdapter:BaseAdapter(){
        override fun getCount()=legendRows.size
        override fun getItem(position:Int)=legendRows[position]
        override fun getItemId(position:Int)=legendRows[position].key
        override fun hasStableIds()=true
        override fun areAllItemsEnabled()=false
        override fun isEnabled(position:Int)=legendRows[position].kind!=2
        override fun getView(position:Int,convertView:View?,parent:ViewGroup):View{
            val row=getItem(position)
            val container=(convertView as? LinearLayout)?:LinearLayout(ctx).apply{orientation=LinearLayout.HORIZONTAL;gravity=Gravity.CENTER_VERTICAL;addView(TextView(ctx));addView(TextView(ctx))}
            val v=container.getChildAt(0) as TextView;val arrow=container.getChildAt(1) as TextView
            val isPoint=row.kind==3; val section=row.kind==2; val isCategory=row.kind==1
            val off=if(row.cat==0)disabled.size==30 else row.cat in disabled
            val selected=isPoint&&row.point?.id==chosen?.id
            label(v,row.text,if(isPoint)14f else if(section)12f else 16f,if(section)cyan else Color.WHITE)
            v.typeface=if(isPoint)din else visby
            v.gravity=Gravity.CENTER_VERTICAL;v.maxLines=2;v.ellipsize=android.text.TextUtils.TruncateAt.END
            v.setPadding((8*u).toInt(),(4*u).toInt(),(8*u).toInt(),(4*u).toInt())
            v.maxWidth=((if(isCategory)242 else 280)*u).toInt();v.compoundDrawablePadding=(7*u).toInt()
            val cat=categories[row.cat]; val icon=if(row.point!=null)estateStateIcon(row.point) else cat.icon
            val d=if(icon!=0&&!section)markerDrawable(icon,cat.tint)?.apply{val size=(21*u).toInt();setBounds(0,0,size,size)} else null
            v.setCompoundDrawables(d,null,null,null)
            v.background=bg(if(selected)0xcf155975.toInt() else if(section)0x991b2931.toInt() else 0xbb101014.toInt(),5f)
            v.alpha=if(off).38f else 1f
            v.layoutParams=LinearLayout.LayoutParams(-2,-2)
            v.setOnClickListener(if(section)null else View.OnClickListener{when(row.kind){0,1->toggleCategory(row.cat);3->row.point?.let{if(disabled.remove(it.cat)){updateVisiblePoints();refreshRows()};select(it);centerOn(it)}}})
            v.isClickable=!section
            arrow.visibility=if(isCategory)View.VISIBLE else View.GONE
            label(arrow,if(row.cat==expandedCategory)"⌄" else "›",20f)
            arrow.alpha=if(off).55f else 1f;arrow.background=bg(0xbb101014.toInt(),5f)
            arrow.layoutParams=LinearLayout.LayoutParams((28*u).toInt(),(30*u).toInt()).apply{leftMargin=(3*u).toInt()}
            arrow.setOnClickListener(if(isCategory)View.OnClickListener{expandCategory(row.cat)} else null)
            container.setPadding(((if(isPoint||section)18 else 0)*u).toInt(),(2*u).toInt(),0,(2*u).toInt())
            container.layoutParams=AbsListView.LayoutParams(-1,((if(section)29 else 35)*u).toInt().coerceAtLeast(1))
            container.animate().cancel();container.alpha=1f
            if((isPoint||section)&&row.cat==expandedCategory&&SystemClock.uptimeMillis()-expandedAt<180){container.alpha=.25f;container.animate().alpha(1f).setDuration(150).start()}
            return container
        }
    }
    private fun valid()=snap.size>=13&&snap[2].isFinite()&&snap[2]>0f
    private fun showCatalogueMessage(message:String){
        catalogMessage=message
        
    }
    private fun showRouteMessage(message:String){
        routeMessageUntil=SystemClock.uptimeMillis()+5000L
        if(message!="GPS активирован"&&message!="Маршрут удалён")Toast.makeText(ctx,message,Toast.LENGTH_SHORT).show()
    }
    private fun send(op:Int,q:Int,p:Point?=null):Boolean{
        val j=JSONObject().put("op",op).put("q",q)
        if(p!=null)j.put("id",p.id).put("x",(p.x*10).roundToInt()).put("y",(p.y*10).roundToInt()).put("z",(p.z*10).roundToInt())
        val samp=Samp.getInstance() ?: return false
        Log.d("MAP75","send op=$op q=$q")
        samp.sendServerGuiPacket(75,j.toString().toByteArray(Charsets.UTF_8))
        return true
    }
    private fun requestCatalogue(){
        if(closed||catalogPending)return
        HudLegendStore.noteMapRequest();catalogue=next();catalogPending=true;catalogStarted=false;staging.clear()
        if(!catalogDone&&catalogFailures==0)showCatalogueMessage("${items.size} статических · синхронизация…")
        val q=catalogue
        if(!send(1,q)){catalogueFailed("Нет подключения к игре");return}
        overlay.postDelayed({if(!closed&&catalogue==q&&catalogPending){catalogueFailed(if(catalogStarted)"Каталог получен не полностью" else "Сервер не ответил · повторить")}},6500)
    }
    private fun catalogueFailed(message:String){
        catalogPending=false;catalogStarted=false;staging.clear();catalogFailures++
        showCatalogueMessage(if(catalogDone)"${items.size} объектов · повторить" else "${items.size} статических · $message")
        Log.w("MAP75","catalogue q=$catalogue: $message")
    }
    private fun receive(j:JSONObject){
        if(closed)return
        val q=j.optInt("q");when(j.optInt("kind",-1)) {
            0 -> if(q==catalogue&&catalogPending){staging.clear();catalogStarted=true}
            1 -> if(q==catalogue&&catalogPending&&catalogStarted){ for(line in j.optString("rows").lineSequence()){val a=line.split('\t',limit=6);if(a.size!=6)continue;val id=a[0].toIntOrNull()?:continue;val cat=a[1].toIntOrNull()?:continue;val x=(a[2].toIntOrNull()?:continue)/10f;val y=(a[3].toIntOrNull()?:continue)/10f;val z=(a[4].toIntOrNull()?:continue)/10f;if(id>0&&cat in 1 until categories.size&&abs(x)<=3000&&abs(y)<=3000&&abs(z)<=10000&&staging.size<4096)staging[id]=Point(id,cat,x,y,z,a[5].take(96))} }
            2 -> if(q==catalogue&&catalogPending&&catalogStarted){
                if(j.optInt("ok",1)!=1||j.optInt("count",staging.size)!=staging.size){catalogueFailed("Неполный каталог · повторить");return}
                val changed=items!=staging
                val old=chosen
                if(changed||!catalogDone){
                    items.clear();items.putAll(staging)
                    grouped=items.values.groupBy{it.cat}
                    if(expandedCategory!=0&&grouped[expandedCategory].isNullOrEmpty())expandedCategory=0
                    updateVisiblePoints()
                    syncNativeCatalogue(items.values.flatMap{listOf(it.x,it.y)}.toFloatArray())
                    if(old!=null&&old.id>0&&waiting==0&&waitGround==0){
                        val updated=items[old.id]
                        chosen=updated?:if(isTracked())old else items.values.firstOrNull{it.x==old.x&&it.y==old.y&&it.z==old.z}
                    }
                    refreshRows();updateInfo();map.invalidate()
                }
                catalogDone=true;catalogPending=false;catalogStarted=false;staging.clear();catalogFailures=0
                showCatalogueMessage("${items.size} объектов")
                Log.d("MAP75","catalogue q=$q rows=${items.size}")
            }
            4 -> if(q==teleportWaiting){teleportWaiting=0;if(j.optInt("ok")!=1)showRouteMessage("Перемещение недоступно") }
            3 -> if(q==waiting){
                waiting=0
                if(j.optInt("ok")==1){
                    clearLegacyWaypoint()
                    if(waitingStop){accepted=null;wasTracked=false;if(chosen?.id==-1)chosen=null}
                    else{accepted=chosen;acceptedUntil=SystemClock.uptimeMillis()+4000;wasTracked=true}
                    showRouteMessage(if(waitingStop)"Маршрут удалён" else "GPS активирован")
                }else showRouteMessage(when(j.optInt("reason")){
                    1->"Слишком частый запрос GPS"
                    2->"Выйдите из интерьера для GPS"
                    3->"GPS недоступен во время задания или лечения"
                    4->"Некорректная точка назначения"
                    else->"Сервер отклонил запрос GPS"
                })
                updateInfo()
            }
        }
    }
    private fun isTracked():Boolean {val p=chosen?:return false;if(accepted?.let{it.id==p.id&&it.x==p.x&&it.y==p.y}==true&&SystemClock.uptimeMillis()<acceptedUntil)return true;return valid()&&snap[6]>0f&&hypot(p.x-snap[7],p.y-snap[8])<2f}
    private fun select(p:Point?,offerTeleport:Boolean=false){if(waiting!=0||waitGround!=0)return;chosen=p;wasTracked=isTracked();teleportGround=0;if(p?.id==-1){groundSerial=next();mapGround(groundSerial,p.x,p.y);if(offerTeleport){teleportGround=groundSerial;val q=groundSerial;overlay.postDelayed({if(!closed&&teleportGround==q){teleportGround=0;showRouteMessage("Высота точки недоступна")}},3500)}};legendAdapter.notifyDataSetChanged();updateInfo();map.invalidate()}
    private fun requestTeleport(p:Point){
        val now=SystemClock.uptimeMillis();if(teleportWaiting!=0||now-lastTeleportAt<1200)return
        lastTeleportAt=now;val q=next();teleportWaiting=q
        if(!send(4,q,p)){teleportWaiting=0;return}
        overlay.postDelayed({if(!closed&&teleportWaiting==q){teleportWaiting=0;showRouteMessage("Нет ответа на запрос перемещения")}},6500)
    }
    private fun updateInfo(){val p=chosen;info.visibility=if(p==null)View.GONE else View.VISIBLE;if(p==null)return;title.text=p.name;val icon=if(p.id<0)R.drawable.map_icon_v105_pin else estateStateIcon(p);if(targetIconKey!=icon){targetIconKey=icon;targetIcon.setImageDrawable(markerDrawable(icon,if(p.id<0)0 else categories[p.cat].tint))};distance.text=if(valid()&&snap[5]>0f)"${hypot(p.x-snap[3],p.y-snap[4]).roundToInt()} м" else "— м";val tracked=isTracked();action.text=when{waiting!=0||waitGround!=0->"Подождите…";tracked->"Перестать отслеживать";else->"Отслеживать"};val actionState=if(waiting!=0||waitGround!=0)2 else if(tracked)1 else 0;if(lastActionState!=actionState){lastActionState=actionState;action.setTextColor(if(tracked)0xff152027.toInt() else Color.WHITE);action.background=bg(if(tracked)0xfff0f3f5.toInt() else if(actionState==2)0xff34434b.toInt() else 0xff155975.toInt(),6f);action.isEnabled=actionState!=2}}
    private fun issue(stop:Boolean,p:Point?){
        waiting=next();waitingStop=stop
        val q=waiting
        if(!send(if(stop)3 else 2,waiting,p)){waiting=0;showRouteMessage("Нет подключения к игре");updateInfo();return}
        overlay.postDelayed({if(!closed&&waiting==q){waiting=0;showRouteMessage("GPS: сервер не ответил");updateInfo()}},6500)
        updateInfo()
    }
    private fun track(){val p=chosen?:return;if(waiting!=0||waitGround!=0)return;if(isTracked()){issue(true,null);return};if(p.id!=-1){issue(false,p);return};if(valid()&&snap[9].toInt()==groundSerial){issue(false,p.copy(z=snap[10]));return};waitGround=groundSerial;val q=waitGround;overlay.postDelayed({if(!closed&&waitGround==q){waitGround=0;showRouteMessage("Высота точки недоступна · повторите выбор");updateInfo()}},3000);updateInfo()}
    private fun readFrame(){snap=mapSnapshot();if(!valid())return;val active=snap[6]>0f;if(teleportGround!=0&&snap[9].toInt()==teleportGround){teleportGround=0;chosen?.takeIf{it.id==-1}?.let{requestTeleport(it.copy(z=snap[10]))}};if(waitGround!=0&&snap[9].toInt()==waitGround){waitGround=0;chosen?.let{issue(false,it.copy(z=snap[10]))}}
        if(active&&chosen==null&&!activeBefore){chosen=items.values.minByOrNull{hypot(it.x-snap[7],it.y-snap[8])}?.takeIf{hypot(it.x-snap[7],it.y-snap[8])<2f}?:Point(-1,0,snap[7],snap[8],0f,"Активная метка");wasTracked=true}
        if(!active&&activeBefore&&wasTracked&&waiting==0){if(chosen?.id==-1)chosen=null;wasTracked=false;accepted=null}
        activeBefore=active;if(isTracked())wasTracked=true;if(frame++%6==0)updateInfo()

    }
    override fun destroy(){if(closed)return;closed=true;overlay.removeCallbacks(refreshTask);scroll.animate().cancel();if(current===this)current=null;toggleMap(false);super.destroy();exitCallback?.invoke()}
    override fun receivePacket(type:Int,data:String?){if(data!=null)try{receive(JSONObject(data))}catch(_:Exception){}}
    private inner class MapSurface:View(ctx){
        private val paint=Paint(Paint.ANTI_ALIAS_FLAG);private val path=Path();private val drawnPoints=ArrayList<Point>();private val cells=HashSet<Long>();private var lastX=0f;private var lastY=0f;private var lastSpan=0f;private var moved=false;private var downX=0f;private var downY=0f
        private fun sx(x:Float)=(snap[0]+x*snap[2])*height
        private fun sy(y:Float)=(snap[1]-y*snap[2])*height
        private fun pin(c:Canvas,x:Float,y:Float,r:Float){paint.color=0xffef4452.toInt();paint.style=Paint.Style.FILL;path.reset();path.moveTo(x,y+r);path.lineTo(x-r*.8f,y-r*.05f);path.quadTo(x-r*1.1f,y-r*1.4f,x,y-r*1.4f);path.quadTo(x+r*1.1f,y-r*1.4f,x+r*.8f,y-r*.05f);path.close();c.drawPath(path,paint);paint.color=0xff591e26.toInt();c.drawCircle(x,y-r*.55f,r*.3f,paint)}
        private fun collectMarkers(sz:Float){
            drawnPoints.clear();cells.clear()
            val scale=snap[2]*448f*2990f
            val progress=((scale-wideScale)/(closeScale-wideScale)).coerceIn(0f,1f)
            val detailed=scale>=defaultScale*.98f
            val cell=if(detailed)max(1f,sz*.85f) else max(sz*1.35f,(wideCell+(closeCell-wideCell)*progress)*u)
            fun add(p:Point,force:Boolean=false){
                val x=sx(p.x);val y=sy(p.y)
                if(x < -sz||x>width+sz||y< -sz||y>height+sz)return
                if(!force&&!detailed&&scale<categories[p.cat].minZoom)return
                val gx=floor(p.x*snap[2]*height/cell).toInt();val gy=floor(p.y*snap[2]*height/cell).toInt()
                val key=(gx.toLong() shl 32) xor (gy.toLong() and 0xffffffffL)
                if(key in cells)return
                val minGap=if(detailed)sz*.85f else sz*1.35f
                if(drawnPoints.any{hypot(sx(it.x)-x,sy(it.y)-y)<minGap})return
                cells.add(key);drawnPoints.add(p)
            }
            chosen?.takeIf{it.id>0&&it.cat !in disabled}?.let{add(it,true)}
            for(p in visiblePoints)if(p.id!=chosen?.id)add(p)
        }
        override fun onDraw(c:Canvas){super.onDraw(c);if(closed)return;readFrame();if(valid()){
            val shade=LinearGradient(0f,0f,0f,height*.17f,0x99000000.toInt(),Color.TRANSPARENT,Shader.TileMode.CLAMP);paint.shader=shade;paint.style=Paint.Style.FILL;c.drawRect(0f,0f,width.toFloat(),height*.17f,paint);paint.shader=null;val sz=max(9f,height*.016f);paint.style=Paint.Style.STROKE;paint.strokeWidth=max(3f,height*.008f);paint.strokeCap=Paint.Cap.ROUND;paint.strokeJoin=Paint.Join.ROUND;path.reset()
            // Native route has bounded rounded corners; draw a contrasting outline without inventing road geometry.
            if(snap[6]>0f&&snap[5]>0f&&snap.size>=17){path.moveTo(sx(snap[3]),sy(snap[4]));var i=13;while(i+1<snap.size){path.lineTo(sx(snap[i]),sy(snap[i+1]));i+=2};path.lineTo(sx(snap[7]),sy(snap[8]));val lineWidth=paint.strokeWidth;paint.color=0xd91b252b.toInt();paint.strokeWidth=lineWidth+2*u;c.drawPath(path,paint);paint.strokeWidth=lineWidth;paint.color=0xffef3048.toInt();c.drawPath(path,paint)}

            collectMarkers(sz)
            fun drawPoint(p:Point){
                val x=sx(p.x);val y=sy(p.y);val cat=categories[p.cat];val icon=estateStateIcon(p);val key=icon
                val d=images.getOrPut(key){markerDrawable(icon,cat.tint)?:ctx.getDrawable(R.drawable.map_icon_v97_task)!!}
                val r=if(chosen?.id==p.id)sz*1.35f else sz
                drawMapDrawable(c,d,x,y,r)
            }
            for(p in drawnPoints.asReversed())drawPoint(p)
            chosen?.let{val x=sx(it.x);val y=sy(it.y);if(it.id==-1)pin(c,x,y,sz)else if(it.cat !in disabled){paint.style=Paint.Style.STROKE;paint.strokeWidth=2*u;paint.color=yellow;c.drawCircle(x,y,sz*1.6f,paint)}}
            if(snap[6]>0f&&chosen?.let{hypot(it.x-snap[7],it.y-snap[8])<2f&& (it.id==-1||it.cat !in disabled)}!=true)pin(c,sx(snap[7]),sy(snap[8]),sz)
            if(snap[5]>0f&&snap.size>=13&&nativeCustomPointer())drawPlayerArrow(c,paint,sx(snap[3]),sy(snap[4]),snap[11],-snap[12],max(8f,height*.022f))
        }else drawnPoints.clear();postInvalidateOnAnimation()}
        private fun tap(x:Float,y:Float){if(!valid()||waiting!=0||waitGround!=0)return;val hit=drawnPoints.minWithOrNull(compareBy<Point>{hypot(sx(it.x)-x,sy(it.y)-y)}.thenByDescending{it.cat==15})?.takeIf{hypot(sx(it.x)-x,sy(it.y)-y)<max(16f,height*.028f)};if(hit!=null){select(hit);return};val wx=(x/height-snap[0])/snap[2];val wy=(snap[1]-y/height)/snap[2];if(abs(wx)<=3000&&abs(wy)<=3000)select(Point(-1,0,wx,wy,0f,"Своя метка"),true)}
        override fun onTouchEvent(e:MotionEvent):Boolean{
            if(height<=0)return true
            when(e.actionMasked){
                MotionEvent.ACTION_DOWN->{lastX=e.x;lastY=e.y;downX=e.x;downY=e.y;lastSpan=0f;moved=false;return true}
                MotionEvent.ACTION_POINTER_DOWN->{moved=true;lastSpan=0f;return true}
                MotionEvent.ACTION_MOVE->{
                    if(e.pointerCount>=2){
                        val x=(e.getX(0)+e.getX(1))/2;val y=(e.getY(0)+e.getY(1))/2
                        val span=hypot(e.getX(0)-e.getX(1),e.getY(0)-e.getY(1))
                        if(lastSpan>1f&&span>1f)mapGesture((x-lastX)/height,(y-lastY)/height,lastX/height,lastY/height,(span/lastSpan).coerceIn(.75f,1.33f))
                        lastSpan=span;lastX=x;lastY=y;moved=true
                    }else{
                        val x=e.x;val y=e.y
                        if(!moved&&hypot(x-downX,y-downY)>ViewConfiguration.get(ctx).scaledTouchSlop)moved=true
                        if(moved&&lastSpan==0f)mapGesture((x-lastX)/height,(y-lastY)/height,lastX/height,lastY/height,1f)
                        lastSpan=0f;lastX=x;lastY=y
                    };return true
                }
                MotionEvent.ACTION_POINTER_UP->{
                    lastSpan=0f;val remain=(0 until e.pointerCount).filter{it!=e.actionIndex}
                    if(remain.size==1){lastX=e.getX(remain[0]);lastY=e.getY(remain[0])}
                    moved=true;return true
                }
                MotionEvent.ACTION_UP->{if(!moved){tap(e.x,e.y);performClick()};lastSpan=0f;return true}
                MotionEvent.ACTION_CANCEL->{moved=true;lastSpan=0f;return true}
            };return true
        }
        override fun performClick():Boolean{super.performClick();return true}
    }
}
