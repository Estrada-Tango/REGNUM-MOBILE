package com.multirium.mobile.launcher.util

import android.content.Context
import com.multirium.mobile.launcher.web.ServerInfoResponse

object ServerSelectionStore {
    private fun prefs(context: Context) = context.getSharedPreferences("server_prefs", Context.MODE_PRIVATE)

    fun selectedId(context: Context): Int = prefs(context).getInt("serverId", 1)

    fun save(context: Context, server: ServerInfoResponse) {
        prefs(context).edit()
            .putInt("serverId", server.serverId)
            .putString("serverName", server.serverName)
            .putString("serverColor", server.serverColor)
            .putString("bonusLabel", server.bonusLabel)
            .putInt("onlinePlayers", server.onlinePlayers)
            .putInt("maxPlayers", server.maxPlayers)
            .putBoolean("isAvailable", server.isAvailable)
            .putString("description", server.description)
            .putString("ip", server.ip)
            .putString("port", server.port)
            .apply()
    }

    /** Refresh cached metadata from the same JSON; retain the selected ID when still present. */
    fun reconcile(context: Context, servers: List<ServerInfoResponse>) {
        val previous = selectedId(context)
        val selected = servers.firstOrNull { it.serverId == previous }
            ?: servers.firstOrNull { it.isAvailable }
            ?: servers.firstOrNull()
        if (selected != null) save(context, selected)
        else prefs(context).edit().remove("serverId").putString("serverName", "Нет серверов")
            .putInt("onlinePlayers",0).putInt("maxPlayers",0).putBoolean("isAvailable",false)
            .remove("description").remove("ip").remove("port").remove("serverColor").remove("bonusLabel").apply()
    }
}
