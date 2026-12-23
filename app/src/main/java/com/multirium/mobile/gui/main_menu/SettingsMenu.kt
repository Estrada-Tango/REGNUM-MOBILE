package com.multirium.mobile.gui.pausemenu

import android.content.Context
import android.view.View
import android.widget.Toast
import androidx.recyclerview.widget.LinearLayoutManager
import androidx.recyclerview.widget.RecyclerView
import com.multirium.mobile.core.Samp.activity
import com.multirium.mobile.databinding.SettingsMenuLayoutBinding
import com.multirium.mobile.gui.NativeGui
import com.multirium.mobile.gui.util.InterfaceStyle
import com.multirium.mobile.gui.util.InterfaceSelector
import com.multirium.mobile.gui.chat.ChatLayoutEditor
import com.multirium.mobile.gui.main_menu.adapter.SettingsCategoryAdapter
import com.multirium.mobile.gui.main_menu.adapter.SettingsParamsAdapter
import com.multirium.mobile.gui.main_menu.obj.SettingCategory
import com.multirium.mobile.gui.main_menu.obj.SettingDeep
import com.multirium.mobile.gui.main_menu.obj.SettingParam
import com.multirium.mobile.gui.main_menu.obj.SettingsCategory
import com.multirium.mobile.gui.main_menu.obj.SettingsType
import com.multirium.mobile.gui.main_menu.utils.SettingMenuUtil
import com.multirium.mobile.launcher.util.JsonUtilKt
import kotlin.jvm.internal.Reflection

class SettingsMenu : NativeGui<SettingsMenuLayoutBinding>(Reflection.getOrCreateKotlinClass(SettingsMenuLayoutBinding::class.java), false, false, true, false) {
    val bind = getBinding() as SettingsMenuLayoutBinding
    lateinit var exitCallback: Function0<Unit>
    private val categoryAdapter = SettingsCategoryAdapter()
    private val paramsAdapter = SettingsParamsAdapter(0, 0)
    private val util = SettingMenuUtil.INSTANCE
    private val data = mutableMapOf<SettingCategory, List<SettingParam>>()
    private val categories = listOf("ОБЩИЕ", "УПРАВЛЕНИЕ", "ГРАФИКА", "ЗВУК")
    private var tab = 0
    private enum class Page { MAIN, CHAT, RECORDER }
    private var recorderPage: View? = null
    private var page = Page.MAIN

    init {
        bind.categoryRc.layoutManager = LinearLayoutManager(activity, RecyclerView.VERTICAL, false)
        bind.settingsRc.layoutManager = LinearLayoutManager(activity, RecyclerView.VERTICAL, false)
        bind.categoryRc.itemAnimator = null
        bind.settingsRc.itemAnimator = null
        bind.categoryRc.adapter = categoryAdapter
        bind.settingsRc.adapter = paramsAdapter
        bind.backBtn.setOnClickListener {
            if (page != Page.MAIN) { page = Page.MAIN; render() }
            else if (::exitCallback.isInitialized) exitCallback.invoke()
        }
        bind.defaultSettings.setOnClickListener { resetCurrent() }
        categoryAdapter.onClick = { _, pos -> tab = pos; page = Page.MAIN; render() }
    }

    fun showSettingsMenu() {
        activity.runOnUiThread {
            SettingCategory.values().forEach { load(it) }
            render()
        }
    }

    fun showRecorderSettings() {
        activity.runOnUiThread {
            SettingCategory.values().forEach { load(it) }
            tab = 0
            page = Page.RECORDER
            render()
        }
    }
    private fun filename(category: SettingCategory) = when (category) {
        SettingCategory.PERSONALIZATION -> SettingMenuUtil.PERSONALIZATION_SETTINGS
        SettingCategory.CONTROL -> SettingMenuUtil.CONTROL_SETTINGS
        SettingCategory.GRAPHIC -> SettingMenuUtil.GRAPHIC_SETTINGS
        SettingCategory.AUDIO -> SettingMenuUtil.AUDIO_SETTINGS
        SettingCategory.GAME -> SettingMenuUtil.GAME_SETTINGS
    }
    private fun load(category: SettingCategory) {
        val items = util.loadSettings(category)
        data[category] = items
        items.filter { it.type != SettingsType.BUTTON }.forEach { param ->
            param.deeps.forEach { deep ->
                deep.callback = {
                    if (deep.isActive) {
                        // Keyboard selection is read from the existing personalization JSON by Chat.java.
                        if (category != SettingCategory.PERSONALIZATION) SettingMenuUtil.updateMenuParam(param.paramId, deep.value)
                        util.saveJsonToFile(JsonUtilKt.toStringJson(items), filename(category))
                    }
                }
            }
        }
    }
    private fun rows(category: SettingCategory) = data[category].orEmpty()
    private fun action(title: String, callback: () -> Unit) = SettingParam(-1, SettingsType.BUTTON, title, listOf(SettingDeep("", 0, false, 0, 0, false, callback)))
    private val debugPrefs get() = activity.getSharedPreferences("lr_settings_ui", Context.MODE_PRIVATE)
    private fun debugRow(): SettingParam {
        val enabled = debugPrefs.getBoolean("render_debug", true)
        val row = SettingParam(-2, SettingsType.CHECKBOX, "ОТОБРАЖАТЬ ДЕБАГ", listOf(
            SettingDeep("ДА", 1, enabled, 0, 0, false, null),
            SettingDeep("НЕТ", 0, !enabled, 0, 0, false, null)))
        row.deeps.forEach { deep -> deep.callback = {
            if (deep.isActive) debugPrefs.edit().putBoolean("render_debug", deep.value == 1).apply()
        } }
        return row
    }
    private fun pending(title: String) = action(title) { Toast.makeText(activity, "Будет подключено позже", Toast.LENGTH_SHORT).show() }
    private fun controls(vehicle: Boolean) {
        val editor = SettingsControl()
        bind.root.visibility = View.GONE
        editor.exitCallback = {
            editor.destroy()
            bind.root.visibility = View.VISIBLE
        }
        if (vehicle) editor.showOnVehicleControl() else editor.showOnFootControl()
    }
    private val chatPrefs get() = activity.getSharedPreferences("lr_chat_settings", Context.MODE_PRIVATE)
    private fun chatRows(): List<SettingParam> {
        fun slider(title: String, key: String, default: Int, min: Int, max: Int): SettingParam {
            val deep = SettingDeep(null, chatPrefs.getInt(key, default).coerceIn(min, max), true, min, max, true, null)
            deep.callback = { chatPrefs.edit().putInt(key, deep.value).apply() }
            return SettingParam(-10, SettingsType.SEEKBAR, title, listOf(deep))
        }
        fun choices(title: String, options: List<String>, selected: Int, save: (Int) -> Unit): SettingParam {
            val deeps = options.mapIndexed { i, name -> SettingDeep(name, i, i == selected, 0, 0, false, null) }
            deeps.forEach { deep -> deep.callback = { if (deep.isActive) save(deep.value) } }
            return SettingParam(-11, SettingsType.CHECKBOX, title, deeps)
        }
        fun toggle(title: String, key: String, default: Boolean) = choices(title, listOf("НЕТ", "ДА"), if (chatPrefs.getBoolean(key, default)) 1 else 0) { chatPrefs.edit().putBoolean(key, it == 1).apply() }
        return listOf(
            choices("СТИЛЬ ЧАТА", listOf("С ОБВОДКОЙ", "С ФОНОМ"), chatPrefs.getInt("chat.style", 0).coerceIn(0, 1)) { chatPrefs.edit().putInt("chat.style", it).apply() },
            choices("ВРЕМЯ У СООБЩЕНИЙ", listOf("СКРЫТЬ", "ЧЧ:ММ", "ЧЧ:ММ:СС"), chatPrefs.getInt("chat.timeMode", if (chatPrefs.getBoolean("chat.messageTime", false)) 1 else 0).coerceIn(0, 2)) { chatPrefs.edit().putInt("chat.timeMode", it).remove("chat.messageTime").apply() },
            slider("РАЗМЕР ШРИФТА В ЧАТЕ", "chat.fontSize", 10, 5, 20),
            slider("ВЫСОТА ЧАТА", "chat.height", 40, 20, 60),
            slider("ПРОЗРАЧНОСТЬ ЧАТА", "chat.transparency", 10, 1, 10),
            action("РЕДАКТОР РАСПОЛОЖЕНИЯ ЧАТА") { ChatLayoutEditor.show(activity, bind.root) { render() } },
            toggle("ПОДСКАЗКИ КОМАНД", "chat.commandHelper", true)
        ) + rows(SettingCategory.PERSONALIZATION)
    }
    private fun render() {
        categoryAdapter.addAll(categories.mapIndexed { i, name -> SettingsCategory(name, tab == i) })
        bind.settingsTitle.text = if (page == Page.CHAT) "НАСТРОЙКИ ЧАТА" else if (page == Page.RECORDER) "НАСТРОЙКИ ЗАПИСИ" else "НАСТРОЙКИ"
        recorderPage?.let { bind.settingsContainer.removeView(it) }
        recorderPage = null
        bind.settingsRc.visibility = if (page == Page.RECORDER) View.GONE else View.VISIBLE
        if (page == Page.RECORDER) {
            val view = inflater.inflate(com.multirium.mobile.R.layout.rec_native_settings, bind.settingsContainer, false)
            bind.settingsContainer.addView(view)
            recorderPage = view
            bind.settingsRestartHint.visibility = View.GONE
            com.multirium.mobile.core.Samp.getInstance().recorderUi.bindSettings(view, bind.root) { render() }
            return
        }
        val items = if (page == Page.CHAT) chatRows() else when (tab) {
            0 -> listOf(action("НАСТРОЙКИ ЧАТА") { page = Page.CHAT; render() },
                action("НАСТРОЙКИ ЗАПИСИ") { page = Page.RECORDER; render() }, action("СМЕНИТЬ HUD") { InterfaceSelector.show(activity, true, bind.root) }, action("СМЕНИТЬ СПИДОМЕТР") { InterfaceSelector.show(activity, false, bind.root) }, debugRow()) + rows(SettingCategory.PERSONALIZATION) + rows(SettingCategory.GAME)
            1 -> listOf(action("УПРАВЛЕНИЕ ПЕШКОМ") { controls(false) }, action("УПРАВЛЕНИЕ В АВТО") { controls(true) }) + rows(SettingCategory.CONTROL).filter { it.type != SettingsType.BUTTON }
            2 -> rows(SettingCategory.GRAPHIC)
            else -> rows(SettingCategory.AUDIO)
        }
        paramsAdapter.addAll(items)
        bind.settingsRc.scrollToPosition(0)
        bind.settingsRestartHint.visibility = if (tab == 2 && page == Page.MAIN) View.VISIBLE else View.GONE
        if (tab == 2 && page == Page.MAIN) bind.settingsRestartHint.text = if (SettingMenuUtil.isLiveShaderBridgeReady()) "ПРИМЕНЯЕТСЯ В ИГРЕ" else "ЧАСТЬ ЭФФЕКТОВ — ПОСЛЕ ПЕРЕЗАПУСКА"
    }
    private fun resetCurrent() {
        if (page == Page.RECORDER) { com.multirium.mobile.core.Samp.getInstance().recorderUi.reset(); render(); return }
        val category = if (page == Page.CHAT) SettingCategory.PERSONALIZATION else when (tab) {
            0 -> SettingCategory.GAME
            1 -> SettingCategory.CONTROL
            2 -> SettingCategory.GRAPHIC
            else -> SettingCategory.AUDIO
        }
        if (page == Page.CHAT || (page == Page.MAIN && tab == 0)) {
            chatPrefs.edit().remove("chat.x").remove("chat.y").remove("chat.width").remove("chat.style").remove("chat.fontSize").remove("chat.height").remove("chat.transparency").remove("chat.messageTime").remove("chat.timeMode").remove("chat.commandHelper").apply()
        }
        if (page == Page.MAIN && tab == 0) {
            debugPrefs.edit().putBoolean("render_debug", true).apply()
            InterfaceStyle.reset(activity)
            util.setDefaultSettings(SettingCategory.PERSONALIZATION)
            load(SettingCategory.PERSONALIZATION)
        }
        util.setDefaultSettings(category)
        load(category)
        if (category != SettingCategory.PERSONALIZATION) rows(category).filter { it.type != SettingsType.BUTTON }.forEach { param ->
            param.deeps.filter { it.isActive }.forEach { SettingMenuUtil.updateMenuParam(param.paramId, it.value) }
        }
        render()
        Toast.makeText(activity, "Настройки сброшены", Toast.LENGTH_SHORT).show()
    }
    override fun receivePacket(type: Int, data: String?) = Unit
}
