package com.multirium.mobile.gui.dialogs

import android.content.Context
import android.graphics.*
import android.graphics.drawable.GradientDrawable
import android.graphics.drawable.RippleDrawable
import android.content.res.ColorStateList
import android.text.InputFilter
import android.text.InputType
import android.text.method.PasswordTransformationMethod
import android.text.method.HideReturnsTransformationMethod
import android.util.TypedValue
import android.view.Gravity
import android.view.View
import android.view.inputmethod.EditorInfo
import android.view.inputmethod.InputMethodManager
import android.widget.*
import com.multirium.mobile.R
import com.multirium.mobile.core.Samp.activity
import com.multirium.mobile.databinding.ServerAuthLayoutBinding
import com.multirium.mobile.gui.NativeGui
import kotlin.jvm.internal.Reflection
import kotlin.math.min

/** Server-driven authorization wizard. Passwords never enter prefs or logs. */
class ServerAuthScreen(private val id: Int, private val payload: String, private val dialogStyle: Int) :
    NativeGui<ServerAuthLayoutBinding>(Reflection.getOrCreateKotlinClass(ServerAuthLayoutBinding::class.java), false, false, true, true) {
    private val page = (getBinding() as ServerAuthLayoutBinding).root
    private val ink = 0xfff5f4f4.toInt()
    private val muted = 0xffb3b0be.toInt()
    private val amber = 0xffffb132.toInt()
    private val panel = 0xff202026.toInt()
    private val line = 0xff393940.toInt()
    private val bold = activity.resources.getFont(R.font.manrope_bold)
    private val normal = activity.resources.getFont(R.font.manrope_semi_bold)
    private val scale = min(activity.resources.displayMetrics.widthPixels / 1822f, activity.resources.displayMetrics.heightPixels / 800f).coerceAtLeast(.2f)
    private val secretFields = ArrayList<EditText>()
    private var submitted = false
    private var registrationPassword = ""
    private var registrationConfirmation = ""
    private var skinIndex = 0
    private var sexIndex = -1
    private var step = 1
    private val registering = id != 2101
    private val data = payload.split('|', limit=5)
    private val nick = if(data.size>=2 && data[0] in listOf("AX26", "AX28")) data[1] else ""
    private val errorCode = data.getOrNull(2).orEmpty()
    private val savedSkin = if (!registering) data.getOrNull(3)?.toIntOrNull()?.takeIf { it in 0..20000 && it != 74 } else null
    private val starterSkins = listOf(3,4).map { part ->
        data.getOrNull(part).orEmpty().split(',').mapNotNull { it.toIntOrNull() }
    }
    private fun validCatalog() = starterSkins.all { ids -> ids.size == 7 && ids.distinct().size == 7 && ids.all { it in 0..20000 && it != 74 } }
    private fun clothingChoices(sex:Int):List<Int> {
        val excluded = if(sex==0) setOf(5,20,30) else setOf(64)
        return starterSkins.getOrNull(sex).orEmpty().filterNot { it in excluded }
    }
    private fun localStep(next:Int) {
        hideKeyboard()
        secretFields.forEach { it.text.clear() }
        secretFields.clear()
        step=next
        render()
        android.util.Log.i("AXIOMAuth", "local stage=$step")
    }
    private fun hideKeyboard() {
        (activity.getSystemService(Context.INPUT_METHOD_SERVICE) as InputMethodManager).hideSoftInputFromWindow(page.windowToken,0)
    }
    private fun px(v:Int) = (v*scale).toInt().coerceAtLeast(1)
    private fun box(color:Int, stroke:Int = Color.TRANSPARENT, radius:Int=20):GradientDrawable = GradientDrawable().apply {
        setColor(color);cornerRadius=px(radius).toFloat(); if(stroke!=Color.TRANSPARENT)setStroke(px(2),stroke)
    }
    private fun label(text:String, size:Int=30, color:Int=ink, face:Typeface=normal):TextView = TextView(activity).apply {
        this.text=text;setTextColor(color);typeface=face;setTextSize(TypedValue.COMPLEX_UNIT_PX,px(size).toFloat());includeFontPadding=false
    }
    private fun vertical()=LinearLayout(activity).apply{orientation=LinearLayout.VERTICAL}
    private fun horizontal()=LinearLayout(activity).apply{orientation=LinearLayout.HORIZONTAL;gravity=Gravity.CENTER_VERTICAL}
    private fun add(parent:LinearLayout,view:View,height:Int=-2,top:Int=0){parent.addView(view,LinearLayout.LayoutParams(-1,if(height<0)height else px(height)).apply{topMargin=if(top==0)0 else px(top)})}
    private fun surface(selected:Boolean=false, radius:Int=20):GradientDrawable = GradientDrawable(
        GradientDrawable.Orientation.TL_BR, if(selected) intArrayOf(0xff46331b.toInt(),0xff28221c.toInt()) else intArrayOf(0xff24242a.toInt(),0xff1a1a1f.toInt())
    ).apply { cornerRadius=px(radius).toFloat();setStroke(px(if(selected)2 else 1),if(selected)amber else line) }
    private fun ripple(bg:GradientDrawable)=RippleDrawable(ColorStateList.valueOf(0x24ffffff),bg,null)
    private fun action(text:String, primary:Boolean=true, click:()->Unit):TextView = label(text,29,if(primary)0xff19130b.toInt() else ink,bold).apply{
        gravity=Gravity.CENTER; background=ripple(if(primary)GradientDrawable(GradientDrawable.Orientation.LEFT_RIGHT,intArrayOf(0xffff9421.toInt(),0xffffc34f.toInt(),0xffffa428.toInt())).apply{cornerRadius=px(16).toFloat();setStroke(px(1),0xffffd477.toInt())}else surface(radius=14))
        if(primary){elevation=px(7).toFloat();outlineAmbientShadowColor=amber;outlineSpotShadowColor=amber}
        isClickable=true;isFocusable=true;setOnClickListener{if(!submitted && page.isShown)click()}
    }
    private fun send(button:Int,index:Int=-1,text:String=""){
        if(submitted || Dialog.DialogId!=id)return
        submitted=true
        (activity.getSystemService(Context.INPUT_METHOD_SERVICE) as InputMethodManager).hideSoftInputFromWindow(page.windowToken,0)
        // Input-style dialogs use -1 for listitem. Legacy list dialogs must include the selected row text.
        val wireIndex = if (dialogStyle == Dialog.STYLE_INPUT || dialogStyle == Dialog.STYLE_INPUT_PASSWORD) -1 else index
        android.util.Log.i("AXIOMAuth", "response dialog=$id button=$button item=$wireIndex style=$dialogStyle")
        Dialog.INSTANCE.sendResponseInternal(button,wireIndex,text,true)
    }
    init {
        page.elevation=px(64).toFloat()
        page.bringToFront()
        render()
    }
    private fun render() {
        if(step!=3)RegistrationSceneBridge.stop()
        page.removeAllViews()
        if(registering){renderRegistration();return}
        page.setBackgroundColor(0xff141418.toInt())
        page.addView(AuthBackdrop(activity,bold),FrameLayout.LayoutParams(-1,-1))
        val row=horizontal().apply { setPadding(px(48),px(96),px(44),px(34));gravity=Gravity.CENTER_VERTICAL;clipChildren=false;clipToPadding=false }
        page.addView(row,FrameLayout.LayoutParams(-1,-1))
        val sidebar=vertical().apply { setPadding(0,px(18),px(12),0);gravity=Gravity.CENTER_VERTICAL;clipChildren=false }
        row.addView(sidebar,LinearLayout.LayoutParams(0,-1,.19f))
        val v=horizontal().apply{background=surface(true,15);setPadding(px(16),0,px(10),0)}
        v.addView(AuthIcon(activity,"lock",amber),LinearLayout.LayoutParams(px(34),px(34)))
        v.addView(label("Вход в игру",24,ink,bold),LinearLayout.LayoutParams(0,-2,1f).apply{leftMargin=px(14)})
        add(sidebar,v,80)
        add(sidebar,label("ВАШ АККАУНТ",19,muted,bold),top=32)
        val stage=FrameLayout(activity)
        row.addView(stage,LinearLayout.LayoutParams(0,-1,.27f))
        stage.addView(AuthPodium(activity),FrameLayout.LayoutParams(-1,-1))
        if (savedSkin != null) {
            stage.addView(com.multirium.mobile.gui.network.ModelPreview.authHeroHD(activity,savedSkin),
                FrameLayout.LayoutParams(-1,-1).apply { topMargin=px(15);bottomMargin=px(90) })
        } else {
            stage.addView(AuthIcon(activity,"person",0xff66636d.toInt()),FrameLayout.LayoutParams(px(154),px(154),Gravity.CENTER))
        }
        val scroll=ScrollView(activity).apply{isFillViewport=true;isVerticalScrollBarEnabled=false;clipToPadding=false;clipChildren=false}
        row.addView(scroll,LinearLayout.LayoutParams(0,-1,.54f))
        val content=vertical().apply{gravity=Gravity.CENTER_VERTICAL;setPadding(px(20),px(8),px(8),px(10));clipChildren=false;clipToPadding=false}
        scroll.addView(content,FrameLayout.LayoutParams(-1,-2))
        val title="АВТОРИЗАЦИЯ"
        val subtitle="Войдите в свой аккаунт"
        val heading=horizontal().apply{gravity=Gravity.CENTER_VERTICAL}
        heading.addView(View(activity).apply{background=box(amber,radius=5);elevation=px(5).toFloat();outlineSpotShadowColor=amber},LinearLayout.LayoutParams(px(7),px(66)))
        val headingText=vertical();heading.addView(headingText,LinearLayout.LayoutParams(0,-2,1f).apply{leftMargin=px(18)})
        add(headingText,label(title,41,ink,bold));add(headingText,label(subtitle,23,muted),top=7)
        add(content,heading)
        if(nick.isNotEmpty()) add(content,label(nick,23,amber,bold),top=12)
        password(content)
        val back=action("‹  Вернуться",false){goBack()}
        page.addView(back,FrameLayout.LayoutParams(px(184),px(50),Gravity.TOP or Gravity.RIGHT).apply{topMargin=px(23);rightMargin=px(52)})
        page.requestFocus()
    }
    private fun field(parent:LinearLayout,hint:String):EditText{
        val row=horizontal().apply{background=surface(radius=13);setPadding(px(15),0,px(5),0)}
        row.addView(AuthIcon(activity,"lock",muted),LinearLayout.LayoutParams(px(28),px(28)).apply{rightMargin=px(13)})
        val input=EditText(activity).apply{
            setTextColor(ink);setHintTextColor(muted);this.hint=hint;typeface=normal;setTextSize(TypedValue.COMPLEX_UNIT_PX,px(24).toFloat());background=null;isSingleLine=true
            inputType=InputType.TYPE_CLASS_TEXT or InputType.TYPE_TEXT_VARIATION_PASSWORD or InputType.TYPE_TEXT_FLAG_NO_SUGGESTIONS
            transformationMethod=PasswordTransformationMethod.getInstance();filters=arrayOf(InputFilter.LengthFilter(48));imeOptions=EditorInfo.IME_FLAG_NO_EXTRACT_UI or EditorInfo.IME_FLAG_NO_FULLSCREEN or EditorInfo.IME_ACTION_DONE
            setPadding(0,0,0,0);importantForAutofill=View.IMPORTANT_FOR_AUTOFILL_NO;isSaveEnabled=false
        }
        input.typeface=normal
        row.addView(input,LinearLayout.LayoutParams(0,-1,1f))
        val eye=AuthIcon(activity,"eye-off",muted).apply{contentDescription="Показать пароль";isClickable=true;isFocusable=true;setOnClickListener{
            val hide=input.transformationMethod is PasswordTransformationMethod
            input.transformationMethod=if(hide)HideReturnsTransformationMethod.getInstance() else PasswordTransformationMethod.getInstance()
            input.setSelection(input.text.length);glyph=if(hide)"eye" else "eye-off";contentDescription=if(hide)"Скрыть пароль" else "Показать пароль";invalidate()
        }}
        row.addView(eye,LinearLayout.LayoutParams(px(50),-1));add(parent,row,67,12);secretFields.add(input);return input
    }
    private fun valid(s:String)=s.length in 6..48 && s.all{it.code in 33..126}
    private fun password(content:LinearLayout){
        val form=vertical().apply{background=surface(radius=22);setPadding(px(24),px(22),px(24),px(22))}
        add(content,form,top=26)
        val p=field(form,if(registering)"Придумайте пароль" else "Введите пароль")
        val err=label(when(errorCode){"incorrect"->"Неверный пароль";"format"->"Введите 6–48 символов без пробелов";"mismatch"->"Повторите ввод пароля";"selection"->"Не удалось выбрать одежду. Повторите регистрацию.";"wait"->"Подождите две секунды";else->""},23,0xffff8279.toInt())
        err.visibility=if(err.text.isEmpty())View.GONE else View.VISIBLE
        add(form,err,top=10)
        fun submit(){
            val a=p.text.toString()
            when {
                !valid(a)->{err.text="Введите 6–48 символов ASCII без пробелов";err.visibility=View.VISIBLE}
                registering && (!validCatalog() || (0..1).any{clothingChoices(it).isEmpty()})->{err.text="Не получен список одежды. Переподключитесь.";err.visibility=View.VISIBLE}
                registering->{registrationPassword=a;registrationConfirmation=a;localStep(2)}
                else->send(1,-1,a)
            }
        }
        add(content,action(if(registering)"ПРОДОЛЖИТЬ" else "ВОЙТИ"){submit()},80,24)
        p.setOnEditorActionListener{_,_,_->if(!submitted && page.isShown)submit();true}
    }
    private fun renderRegistration(){
        page.setBackgroundColor(0xff17171b.toInt())
        if(step==3){page.setBackgroundColor(Color.TRANSPARENT);skins();return}
        page.addView(AuthBackdrop(activity,bold),FrameLayout.LayoutParams(-1,-1))
        val scroll=ScrollView(activity).apply{isFillViewport=true;isVerticalScrollBarEnabled=false;clipToPadding=false}
        page.addView(scroll,FrameLayout.LayoutParams(px(if(step==1)680 else 900),-1,Gravity.CENTER).apply{topMargin=px(96);bottomMargin=px(30)})
        val content=vertical().apply{gravity=Gravity.CENTER_VERTICAL;setPadding(px(14),px(10),px(14),px(12))}
        scroll.addView(content,FrameLayout.LayoutParams(-1,-2))
        add(content,label(if(step==1)"СОЗДАНИЕ ПАРОЛЯ" else "ВЫБЕРИТЕ ПОЛ",36,ink,bold).apply{gravity=Gravity.CENTER})
        if(step==1)password(content) else gender(content)
        val back=action("‹  Назад",false){goBack()}
        page.addView(back,FrameLayout.LayoutParams(px(168),px(56),Gravity.TOP or Gravity.RIGHT).apply{topMargin=px(24);rightMargin=px(45)})
        page.requestFocus()
    }
    private fun gender(content:LinearLayout){
        val cards=horizontal();add(content,cards,280,28)
        val captions=arrayOf("Мужской","Женский")
        for(i in 0..1){
            val cell=vertical().apply{gravity=Gravity.CENTER;background=ripple(surface(sexIndex==i));setPadding(px(14),px(15),px(14),px(15));isClickable=true;isFocusable=true;contentDescription=captions[i]}
            cards.addView(cell,LinearLayout.LayoutParams(0,-1,1f).apply{if(i==1)leftMargin=px(20)})
            add(cell,label(if(i==0)"♂" else "♀",96,amber,bold).apply{gravity=Gravity.CENTER},132)
            add(cell,label(captions[i],30,ink,bold).apply{gravity=Gravity.CENTER},48)
            cell.setOnClickListener{if(!submitted && page.isShown && step==2 && validCatalog() && clothingChoices(i).isNotEmpty()){sexIndex=i;skinIndex=0;localStep(3)}}
        }
    }
    private fun skins(){
        val list=clothingChoices(sexIndex)
        if(!validCatalog() || list.isEmpty()){
            page.addView(label("Не удалось получить список одежды",30,muted).apply{gravity=Gravity.CENTER},FrameLayout.LayoutParams(-1,-1))
            page.addView(action("Назад",false){goBack()},FrameLayout.LayoutParams(px(240),px(64),Gravity.BOTTOM or Gravity.CENTER_HORIZONTAL));return
        }
        skinIndex=skinIndex.coerceIn(list.indices)
        val fitting=RegistrationClothesView(activity,sexIndex,list,skinIndex,
            onSelect={index->if(!submitted && step==3)skinIndex=index},
            onBack={goBack()},
            onConfirm={if(!submitted && page.isShown && step==3 && sexIndex in 0..1 && skinIndex in list.indices && valid(registrationPassword))send(1,-1,"$registrationPassword $registrationConfirmation $sexIndex ${list[skinIndex]}")})
        page.addView(fitting,FrameLayout.LayoutParams(-1,-1))
    }
    fun goBack(){
        if(submitted)return
        when(step){3->localStep(2);2->{registrationPassword="";registrationConfirmation="";localStep(1)};else->send(0)}
    }
    override fun receivePacket(type:Int,data:String?){}
    override fun destroy(){
        RegistrationSceneBridge.stop()
        if(secretFields.isNotEmpty()) (activity.getSystemService(Context.INPUT_METHOD_SERVICE) as InputMethodManager).hideSoftInputFromWindow(page.windowToken,0)
        secretFields.forEach{it.text.clear()}
        secretFields.clear()
        registrationPassword="";registrationConfirmation=""
        page.visibility=View.GONE
        super.destroy()
    }
}
