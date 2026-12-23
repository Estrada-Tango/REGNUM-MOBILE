package com.multirium.mobile.launcher.fragments.adapter

import android.view.LayoutInflater
import android.view.View
import android.view.ViewGroup
import androidx.recyclerview.widget.RecyclerView
import com.multirium.mobile.databinding.LauncherServersItemBinding
import com.multirium.mobile.launcher.LrServerCardLayout
import com.multirium.mobile.launcher.web.ServerInfoResponse
import kotlin.math.roundToInt

class ServersAdapter(
    servers: List<ServerInfoResponse>,
    selectedServerId: Int,
    private val onServerClick: (ServerInfoResponse?) -> Unit
) : RecyclerView.Adapter<ServersAdapter.ServerViewHolder>() {
    private var servers = servers.toList()
    private var selectedServerId = selectedServerId

    private data class Palette(val start: Int, val end: Int, val border: Int, val fill: Int)
    private val palettes = listOf(
        Palette(0xff75672b.toInt(), 0xff63551e.toInt(), 0xffa99a59.toInt(), 0xffffd93a.toInt()),
        Palette(0xff27566a.toInt(), 0xff1e4a5e.toInt(), 0xff39839b.toInt(), 0xff42c7f3.toInt()),
        Palette(0xff38695e.toInt(), 0xff30584e.toInt(), 0xff609b89.toInt(), 0xff7ff5d1.toInt()),
        Palette(0xff425760.toInt(), 0xff354750.toInt(), 0xff668998.toInt(), 0xff90cde7.toInt())
    )

    fun submitServers(values: List<ServerInfoResponse>, selected: Int) {
        servers = values.toList()
        selectedServerId = selected
        notifyDataSetChanged()
    }

    override fun onCreateViewHolder(parent: ViewGroup, viewType: Int): ServerViewHolder =
        ServerViewHolder(LauncherServersItemBinding.inflate(LayoutInflater.from(parent.context), parent, false))

    override fun onBindViewHolder(holder: ServerViewHolder, position: Int) = holder.bind(servers[position], position)
    override fun getItemCount(): Int = servers.size

    inner class ServerViewHolder(private val binding: LauncherServersItemBinding) : RecyclerView.ViewHolder(binding.root) {
        init {
            binding.root.setOnClickListener {
                val position = bindingAdapterPosition
                if (position != RecyclerView.NO_POSITION) {
                    val server = servers.getOrNull(position)
                    if (server != null && server.isAvailable) onServerClick(server)
                }
            }
        }

        fun bind(server: ServerInfoResponse, position: Int) {
            val available = server.isAvailable
            val palette = palettes[position % palettes.size]
            val selected = server.serverId == selectedServerId
            val percent = if (server.maxPlayers > 0) {
                (server.onlinePlayers.toDouble() / server.maxPlayers.toDouble() * 100).coerceIn(0.0, 100.0).roundToInt()
            } else 0
            val bonus = server.bonusLabel?.trim().orEmpty()
            val region = server.region?.trim().orEmpty()
            binding.launcherServersItemName.text = server.serverName.orEmpty()
            binding.lr42ServerStatus.text = if (!available) "НЕДОСТУПЕН" else region.ifBlank { "ДОСТУПЕН" }
            binding.lr42ServerSignal.setColorFilter(if (available) 0xff21ca68.toInt() else 0xff9a9a9a.toInt())
            binding.lr42ServerBonus.text = bonus
            binding.lr42ServerBonus.visibility = if (available && bonus.isNotEmpty()) View.VISIBLE else View.GONE
            binding.lr42ServerPercent.text = if (available && server.maxPlayers > 0) "$percent%" else "—"
            binding.launcherServersItemProgress.setLoad(if (available) percent else 0, palette.fill)
            binding.lr42ServerLoadLabel.text = if (available) "Загруженность:" else "Сервер выключен"
            (binding.root as LrServerCardLayout).setAppearance(palette.start, palette.end, palette.border, selected, available && bonus.isNotEmpty())
            binding.root.isSelected = selected
            binding.root.isEnabled = available
            binding.root.isFocusable = available
            binding.root.alpha = if (available) 1f else .55f
            binding.root.contentDescription = buildString {
                append(server.serverName.orEmpty())
                if (selected) append(", выбран")
                append(if (available) ", доступен" else ", недоступен")
                if (available && server.maxPlayers > 0) append(", ${server.onlinePlayers} из ${server.maxPlayers}")
                if (!server.description.isNullOrBlank()) append(", ${server.description}")
            }
        }
    }
}
