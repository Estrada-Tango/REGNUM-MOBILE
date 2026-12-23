package com.multirium.mobile.launcher.fragments

import android.graphics.Rect
import android.os.Bundle
import android.view.LayoutInflater
import android.view.View
import android.view.ViewGroup
import androidx.fragment.app.Fragment
import androidx.recyclerview.widget.GridLayoutManager
import androidx.recyclerview.widget.RecyclerView
import com.multirium.mobile.databinding.LauncherServersBinding
import com.multirium.mobile.launcher.MainActivity
import com.multirium.mobile.launcher.fragments.adapter.ServersAdapter
import com.multirium.mobile.launcher.util.Lists
import com.multirium.mobile.launcher.util.ServerSelectionStore
import kotlin.math.roundToInt

class ServerSelectionFragment : Fragment() {
    private var binding: LauncherServersBinding? = null
    private var serversAdapter: ServersAdapter? = null
    private var closing = false

    override fun onCreateView(inflater: LayoutInflater, container: ViewGroup?, savedInstanceState: Bundle?): View {
        val result = LauncherServersBinding.inflate(inflater, container, false)
        binding = result
        return result.root
    }

    override fun onViewCreated(view: View, savedInstanceState: Bundle?) {
        super.onViewCreated(view, savedInstanceState)
        val b = binding ?: return
        closing = false
        val adapter = ServersAdapter(emptyList(), ServerSelectionStore.selectedId(requireContext())) { server ->
            if (server != null && server.isAvailable && !closing && isAdded) {
                ServerSelectionStore.save(requireContext(), server)
                close()
            }
        }
        serversAdapter = adapter
        b.serversAllRc.layoutManager = GridLayoutManager(requireContext(), 4)
        b.serversAllRc.addItemDecoration(object : RecyclerView.ItemDecoration() {
            override fun getItemOffsets(outRect: Rect, view: View, parent: RecyclerView, state: RecyclerView.State) {
                val position = parent.getChildAdapterPosition(view)
                if (position == RecyclerView.NO_POSITION) { outRect.set(0, 0, 0, 0); return }
                val width = if (parent.measuredWidth > 0) parent.measuredWidth else parent.layoutParams.width.coerceAtLeast(1)
                val gap = (width * 26f / 1730f).roundToInt().coerceAtLeast(1)
                val column = position % 4
                outRect.set(column * gap / 4, 0, gap - (column + 1) * gap / 4, gap)
            }
        })
        b.serversAllRc.adapter = adapter
        b.exitBtn.setOnClickListener { close() }
        refreshServers()
    }

    fun refreshServers() {
        val b = binding ?: return
        val context = context ?: return
        val values = Lists.slist.toList()
        serversAdapter?.submitServers(values, ServerSelectionStore.selectedId(context))
        b.lr42ServersEmpty.visibility = if (values.isEmpty()) View.VISIBLE else View.GONE
        b.lr42ServersEmpty.text = when {
            (activity as? MainActivity)?.serversLoading == true -> "Загрузка списка серверов…"
            (activity as? MainActivity)?.serversLoadFailed == true -> "Не удалось загрузить список серверов"
            else -> "Нет доступных серверов"
        }
    }

    private fun close() {
        if (closing || !isAdded || parentFragmentManager.isStateSaved) return
        closing = true
        parentFragmentManager.popBackStack()
    }

    override fun onDestroyView() {
        binding?.serversAllRc?.adapter = null
        serversAdapter = null
        binding = null
        super.onDestroyView()
    }
}
