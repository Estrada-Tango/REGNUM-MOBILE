package com.multirium.mobile.gui.main_menu.adapter

import android.graphics.Color
import android.util.TypedValue
import android.view.Gravity
import android.view.LayoutInflater
import android.view.View
import android.view.ViewGroup
import android.widget.RadioButton
import android.widget.RadioGroup
import android.widget.SeekBar
import androidx.core.content.res.ResourcesCompat
import androidx.recyclerview.widget.RecyclerView
import com.multirium.mobile.R
import com.multirium.mobile.databinding.SettingsMenuItemBinding
import com.multirium.mobile.gui.main_menu.obj.SettingsType
import com.multirium.mobile.gui.main_menu.obj.SettingParam

class SettingsParamsAdapter(var width: Int, var height: Int) : RecyclerView.Adapter<SettingsParamsAdapter.ViewHolder>() {
    val list = mutableListOf<SettingParam>()
    class ViewHolder(val binding: SettingsMenuItemBinding) : RecyclerView.ViewHolder(binding.root)
    override fun onCreateViewHolder(parent: ViewGroup, viewType: Int) = ViewHolder(SettingsMenuItemBinding.inflate(LayoutInflater.from(parent.context), parent, false))
    override fun getItemCount() = list.size
    override fun onBindViewHolder(holder: ViewHolder, position: Int) = with(holder.binding) {
        val param = list[position]
        val res = root.resources
        fun dim(id: Int) = res.getDimensionPixelSize(id)
        fun current() = holder.bindingAdapterPosition.let { it != RecyclerView.NO_POSITION && list.getOrNull(it) === param }
        settingsMenuTitle.text = param.title
        settingsMenuArrow.visibility = View.GONE
        settingsMenuChoices.setOnCheckedChangeListener(null)
        settingsMenuChoices.clearCheck()
        settingsMenuChoices.removeAllViews()
        settingsMenuChoices.visibility = View.GONE
        settingsMenuSliderRow.visibility = View.GONE
        settingsMenuSeekBar.setOnSeekBarChangeListener(null)
        root.setOnClickListener(null)
        root.isClickable = false
        root.isFocusable = false
        val lp = root.layoutParams as RecyclerView.LayoutParams
        lp.width = ViewGroup.LayoutParams.MATCH_PARENT
        lp.height = dim(if (param.type == SettingsType.BUTTON) R.dimen.lr_action_height else R.dimen.lr_setting_height)
        lp.setMargins(0, 0, 0, dim(R.dimen.lr_row_gap))
        root.layoutParams = lp
        when (param.type) {
            SettingsType.BUTTON -> {
                settingsMenuArrow.visibility = View.VISIBLE
                root.isFocusable = true
                root.setOnClickListener { if (current()) param.deeps.firstOrNull()?.callback?.invoke() }
            }
            SettingsType.CHECKBOX -> {
                settingsMenuChoices.visibility = View.VISIBLE
                val options = param.deeps
                val ids = mutableMapOf<Int, Int>()
                options.forEachIndexed { index, deep ->
                    val radio = RadioButton(root.context).apply {
                        id = View.generateViewId()
                        text = deep.name.orEmpty()
                        setTextColor(Color.WHITE)
                        setTextSize(TypedValue.COMPLEX_UNIT_PX, res.getDimension(R.dimen.lr_option_text))
                        typeface = ResourcesCompat.getFont(context, R.font.akrobat_bold)
                        includeFontPadding = false
                        gravity = Gravity.CENTER_VERTICAL
                        maxLines = 2
                        minHeight = 0; minWidth = 0; minimumHeight = 0; minimumWidth = 0
                        background = null
                        buttonTintList = null
                        setButtonDrawable(R.drawable.lr_settings_radio)
                        setPadding(dim(R.dimen.lr_option_pad), 0, dim(R.dimen.lr_choice_gap), 0)
                        layoutParams = RadioGroup.LayoutParams(0, ViewGroup.LayoutParams.MATCH_PARENT, 1f)
                    }
                    ids[radio.id] = index
                    settingsMenuChoices.addView(radio)
                    if (deep.isActive) settingsMenuChoices.check(radio.id)
                }
                if (options.size < 4) settingsMenuChoices.addView(View(root.context), RadioGroup.LayoutParams(0, 1, (4-options.size).toFloat()))
                settingsMenuChoices.setOnCheckedChangeListener { _, checkedId ->
                    val deep = ids[checkedId]?.let { options.getOrNull(it) }
                    if (current() && deep != null) {
                        options.forEach { it.isActive = it === deep }
                        deep.callback?.invoke()
                    }
                }
            }
            SettingsType.SEEKBAR -> param.deeps.firstOrNull()?.let { deep ->
                settingsMenuSliderRow.visibility = View.VISIBLE
                fun label(v: Int) = if (param.paramId == 59 && v == 0) "АВТО" else if (deep.isNoPercent) v.toString() else "$v%"
                settingsMenuSeekBar.max = (deep.maxValue - deep.minValue).coerceAtLeast(0)
                settingsMenuSeekBar.progress = (deep.value - deep.minValue).coerceIn(0, settingsMenuSeekBar.max)
                settingsMenuProgress.text = label(deep.value)
                var dragging = false
                var pending = deep.value
                fun commit() {
                    if (current() && deep.value != pending) { deep.value = pending; deep.callback?.invoke() }
                }
                settingsMenuSeekBar.setOnSeekBarChangeListener(object : SeekBar.OnSeekBarChangeListener {
                    override fun onStartTrackingTouch(bar: SeekBar) { dragging = true }
                    override fun onProgressChanged(bar: SeekBar, progress: Int, fromUser: Boolean) {
                        if (!fromUser || !current()) return
                        pending = progress + deep.minValue
                        settingsMenuProgress.text = label(pending)
                        if (!dragging) commit()
                    }
                    override fun onStopTrackingTouch(bar: SeekBar) { dragging = false; commit() }
                })
            }
        }
        Unit
    }
    fun addAll(items: List<SettingParam>) { val copy = items.toList(); list.clear(); list.addAll(copy); notifyDataSetChanged() }
}
