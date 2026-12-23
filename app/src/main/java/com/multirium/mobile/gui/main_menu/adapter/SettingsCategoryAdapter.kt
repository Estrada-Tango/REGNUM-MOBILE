package com.multirium.mobile.gui.main_menu.adapter

import android.view.LayoutInflater
import android.view.ViewGroup
import androidx.recyclerview.widget.RecyclerView
import com.multirium.mobile.R
import com.multirium.mobile.databinding.SettingsCategoryItemBinding
import com.multirium.mobile.gui.main_menu.obj.SettingsCategory
import com.multirium.mobile.common.EasyAnimation.INSTANCE
import kotlin.jvm.internal.Intrinsics

class SettingsCategoryAdapter : RecyclerView.Adapter<SettingsCategoryAdapter.ViewHolder>() {
    var list: MutableList<SettingsCategory> = mutableListOf()
    class ViewHolder (val binding: SettingsCategoryItemBinding) : RecyclerView.ViewHolder(binding.root)

    lateinit var onClick: Function2<String, Int, Unit>
    override fun onCreateViewHolder(parent: ViewGroup, viewType: Int): ViewHolder {
        val inflater = LayoutInflater.from(parent.context)
        val binding = SettingsCategoryItemBinding.inflate(inflater, parent, false)
        return ViewHolder(binding)
    }

    override fun getItemCount(): Int {
        return list.size
    }

    override fun onBindViewHolder(holder: ViewHolder, position: Int) {
        with(holder.binding){
            settingsCategoryText.text = list[position].name
            val lp = root.layoutParams as RecyclerView.LayoutParams
            val screen = root.resources.displayMetrics.heightPixels
            lp.height = (screen * 0.1025f).toInt().coerceAtLeast(1)
            lp.bottomMargin = if (position == list.lastIndex) 0 else (screen * 0.0175f).toInt()
            root.layoutParams = lp
            if (list[position].isActive) {
                root.setBackgroundResource(R.drawable.lr_settings_category_on)
            } else {
                root.setBackgroundResource(R.drawable.lr_settings_category_off)
            }
            root.setOnClickListener {
                val pos = holder.bindingAdapterPosition
                if (pos == RecyclerView.NO_POSITION) return@setOnClickListener
                list.forEachIndexed { index, item -> item.isActive = index == pos }
                if (::onClick.isInitialized) onClick.invoke(list[pos].name, pos)
            }
        }
    }
    fun addAll(list: List<SettingsCategory>) {
        this.list.clear()
        this.list.addAll(list)
        notifyDataSetChanged()
    }
}