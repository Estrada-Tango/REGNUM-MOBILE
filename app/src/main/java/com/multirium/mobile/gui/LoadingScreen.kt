package com.multirium.mobile.gui

import android.app.Activity
import android.view.LayoutInflater
import android.view.ViewGroup
import com.multirium.mobile.GUIWrapper
import com.multirium.mobile.R
import com.multirium.mobile.launcher.LrMediaBackground
import com.multirium.mobile.launcher.LrScaledLayout
import com.bumptech.glide.Glide
import com.bumptech.glide.RequestManager
import android.widget.FrameLayout
import com.multirium.mobile.databinding.GameLoadScreenBinding
import org.json.JSONObject

class LoadingScreen : GUIWrapper {
    private var binding: GameLoadScreenBinding? = null
    private var activity: Activity? = null
    private var root: ViewGroup? = null
    private var gifRequests: RequestManager? = null

    override fun onShow(data: JSONObject?) {
        if (binding!!.root.parent == null) {
            root!!.addView(binding!!.root)
            gifRequests = Glide.with(binding!!.lr41LoadingSpider)
            gifRequests?.asGif()?.load(R.raw.loading_halloween_spider)?.into(binding!!.lr41LoadingSpider)
        }
    }

    override fun onClose() {
        if (binding!!.root.parent != null) {
            gifRequests?.clear(binding!!.lr41LoadingSpider)
            gifRequests = null
            root!!.removeView(binding!!.root)
        }
    }

    override fun receiveUIpacket(data: JSONObject?) {
        val str = data?.optString("loading", "Загрузка игры...") ?: "Загрузка игры..."
        binding!!.gameStatus.text = if (str.isBlank() || str.startsWith("ИДЁТ ЗАГРУЗКА", ignoreCase = true)) "Загрузка игры..." else str
    }

    companion object {
        @JvmStatic
        fun newInstance(activity: Activity?, root: ViewGroup?): LoadingScreen {
            val screen = LoadingScreen()
            screen.activity = activity
            screen.root = root
            screen.binding =
                GameLoadScreenBinding.inflate(LayoutInflater.from(activity), root, false)
            val context = requireNotNull(activity)
            val media = LrMediaBackground(context, R.drawable.lr40_lr_loading_poster,
                R.raw.game_loading_screen_video, R.raw.liverussia_music_loading)
            (screen.binding!!.root as LrScaledLayout).setEdgeAnchored(true)
            (screen.binding!!.root as FrameLayout).addView(media, 0, FrameLayout.LayoutParams(-1, -1))
            return screen
        }
    }
}