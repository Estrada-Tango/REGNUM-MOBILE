package com.multirium.mobile.gui.main_menu

import android.app.AlertDialog
import android.content.Intent
import android.content.IntentFilter
import android.os.BatteryManager
import android.os.Handler
import android.os.Looper
import android.os.SystemClock
import android.view.View
import android.view.ViewGroup
import com.multirium.mobile.core.Samp
import com.multirium.mobile.core.Samp.activity
import com.multirium.mobile.databinding.PauseMenuBinding
import com.multirium.mobile.gui.NativeGui
import com.multirium.mobile.gui.hud.HudPerformance
import com.multirium.mobile.gui.pausemenu.SettingsMenu
import com.nvidia.devtech.NvEventQueueActivity
import java.util.Locale
import kotlin.jvm.internal.Reflection

class MainMenu : NativeGui<PauseMenuBinding>(
    Reflection.getOrCreateKotlinClass(PauseMenuBinding::class.java), false, false, true, false
) {
    private val bind by lazy { getBinding() as PauseMenuBinding }
    val view: View by lazy { bind.root }
    private val handler = Handler(Looper.getMainLooper())
    private var started = 0L
    private var closed = false
    private val tick = object : Runnable {
        override fun run() {
            if (closed || activity.isFinishing || activity.isDestroyed) return
            val elapsed = (SystemClock.elapsedRealtime() - started) / 1000L
            val clock = if (elapsed >= 3600L) String.format(Locale.US, "%02d:%02d:%02d", elapsed / 3600, elapsed / 60 % 60, elapsed % 60)
                else String.format(Locale.US, "%02d:%02d", elapsed / 60, elapsed % 60)
            bind.pauseSessionTime.text = "На паузе: $clock"
            val ping = HudPerformance.debugSnapshot()[7]
            bind.pausePing.text = if (ping.isNaN() || ping < 0f) "— ms" else "${ping.toInt()}ms"
            val color = when { ping.isNaN() || ping < 0f -> 0xFFB4B4B4.toInt(); ping < 100f -> 0xFF42D84A.toInt(); ping < 200f -> 0xFFFFC54D.toInt(); else -> 0xFFFF5D56.toInt() }
            bind.pausePing.setTextColor(color)
            bind.pauseSignal.setColorFilter(color)
            val battery = try { activity.registerReceiver(null, IntentFilter(Intent.ACTION_BATTERY_CHANGED)) } catch (_: Exception) { null }
            val temp = battery?.getIntExtra(BatteryManager.EXTRA_TEMPERATURE, Int.MIN_VALUE) ?: Int.MIN_VALUE
            bind.pauseTemperature.text = if (temp == Int.MIN_VALUE) "—°C" else String.format(Locale.US, "%.1f°C", temp / 10f)
            bind.pauseTemperature.setTextColor(if (temp == Int.MIN_VALUE) 0xFFB4B4B4.toInt() else if (temp >= 450) 0xFFFF5D56.toInt() else if (temp >= 400) 0xFFFFC54D.toInt() else 0xFF42D84A.toInt())
            handler.postDelayed(this, 1000L)
        }
    }
    external fun exit()
    init { activity.runOnUiThread { setupUI() } }
    private fun setupUI() {
        if (closed) return
        bind.pauseVersion.text = "${HudPerformance.buildType(activity).lowercase(Locale.ROOT)} ${HudPerformance.buildVersion(activity)} ${if (android.os.Process.is64Bit()) "ARMv8" else "ARMv7"}"
        bind.pauseTemperature.contentDescription = "Температура батареи"
        bind.pausePing.contentDescription = "Последний измеренный пинг"
        bind.pauseSettings.setOnClickListener {
            bind.root.visibility = View.GONE
            val settings = SettingsMenu()
            settings.exitCallback = { settings.destroy(); if (!closed) bind.root.visibility = View.VISIBLE }
            settings.showSettingsMenu()
        }
        bind.pauseContinue.setOnClickListener { resumeGame() }
        bind.pauseLeavegame.setOnClickListener { showExitDialog() }
        bind.pauseMap.setOnClickListener {
            val map = MenuMap()
            bind.root.visibility = View.GONE
            map.exitCallback = { if (!closed) bind.root.visibility = View.VISIBLE }
        }
        bind.pauseHelp.setOnClickListener { serverCommand("/help") }
        bind.pauseRule.setOnClickListener { serverCommand("/rules") }
        bind.pauseForum.setOnClickListener { serverCommand("/forum") }
        started = SystemClock.elapsedRealtime()
        handler.removeCallbacks(tick); handler.post(tick)
        bind.root.visibility = View.VISIBLE
    }
    private fun resumeGame() { if (!closed) { destroy(); exit() } }
    private fun serverCommand(command: String) {
        if (closed) return
        resumeGame()
        NvEventQueueActivity.getInstance()?.sendCommand(command.toByteArray(Charsets.UTF_8))
    }
    private fun showExitDialog() {
        AlertDialog.Builder(activity).setTitle("Подтверждение выхода")
            .setMessage("Вы уверены, что хотите выйти из игры?")
            .setPositiveButton("Да") { _, _ ->
                val game = activity as? Samp ?: return@setPositiveButton
                destroy()
                game.exitGame()
            }
            .setNegativeButton("Нет") { dialog, _ -> dialog.dismiss() }.show()
    }
    fun setChildrenVisibility(viewGroup: ViewGroup, toggle: Boolean) { viewGroup.visibility = if (toggle) View.VISIBLE else View.GONE }
    override fun destroy() {
        if (closed) return
        closed = true
        handler.removeCallbacks(tick)
        super.destroy()
    }
    override fun receivePacket(type: Int, data: String?) { /* no additional server packets in existing pause UI */ }
}
