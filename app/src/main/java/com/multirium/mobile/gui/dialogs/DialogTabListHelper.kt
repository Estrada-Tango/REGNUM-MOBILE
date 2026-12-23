package com.multirium.mobile.gui.dialogs

import android.graphics.Typeface
import android.text.Spanned
import android.text.SpannedString
import android.util.TypedValue
import androidx.core.content.res.ResourcesCompat
import com.multirium.mobile.R
import com.multirium.mobile.core.Samp.activity
import com.multirium.mobile.gui.util.Utils

class DialogTabListHelper(val content:String) {
    private val font: Typeface? = ResourcesCompat.getFont(activity, R.font.manrope_semi_bold)
    // The SDP resource may belong to a dependency and not appear in the app's R class.
    // Resolve the same dimension used by the XML table cells at runtime.
    private val fontSize: Int = activity.resources.let { res ->
        val dimensionId = res.getIdentifier("_9sdp", "dimen", activity.packageName)
        if (dimensionId != 0) {
            res.getDimensionPixelSize(dimensionId)
        } else {
            kotlin.math.round(TypedValue.applyDimension(
                TypedValue.COMPLEX_UNIT_DIP, 9f, res.displayMetrics
            )).toInt().coerceAtLeast(1)
        }
    }

    var maxColumnWidths: MutableList<Float> = mutableListOf()

    var rows: MutableList<TabListRow> = mutableListOf()
    init {
        val comparable: Comparable<*>?


        val splitToRows: Iterable<String> = splitToRows()
        val it: Iterator<*> = splitToRows.iterator()
        var i = 0
        if (!it.hasNext()) {
            comparable = null
        } else {

            var valueOf: Comparable<Int> = Integer.valueOf(
                (it.next() as String).split("\t".toRegex()).size
            )
            while (it.hasNext()) {

                val valueOf2: Comparable<Int> = Integer.valueOf(
                    (it.next() as String).split("\t".toRegex()).size
                )
                if (valueOf.compareTo(valueOf2 as Int) < 0) {
                    valueOf = valueOf2
                }
            }
            comparable = valueOf
        }
        val num = comparable as Int?
        i = num ?: i
        val arrayList: MutableList<TabListRow> = mutableListOf()
        for (splitToColumns in splitToRows) {
            arrayList.add(TabListRow(splitToColumns(splitToColumns, i)))
        }
        rows = arrayList
        calculateMaxColumnWidths()
    }

    private fun splitToRows(): List<String> {
        return content.split("\n".toRegex())
    }

    private fun splitToColumns(str: String, i: Int): MutableList<Spanned> {

        val `split$default`: Iterable<String> = str.split("\t".toRegex())

        val arrayList: MutableList<Spanned> = mutableListOf()

        for (transfromColors in `split$default`) {
            arrayList.add(Utils.transfromColors(transfromColors))
        }
        val mutableList: MutableList<Spanned> = arrayList
        while (mutableList.size < i) {
            mutableList.add(SpannedString.valueOf(""))
        }
        return mutableList
    }

    private fun calculateMaxColumnWidths() {
        val comparable: Comparable<Int>?
        val it: Iterator<TabListRow> = rows.iterator()
        if (!it.hasNext()) {
            comparable = null
        } else {
            var valueOf: Comparable<Int> = it.next().columns.size
            while (it.hasNext()) {
                val valueOf2: Comparable<Int> = it.next().columns.size
                if (valueOf < (valueOf2 as Int)) {
                    valueOf = valueOf2
                }
            }
            comparable = valueOf
        }
        val num = comparable as Int?
        val intValue = num ?: 0
        val arrayList: MutableList<Float> = mutableListOf()
        for (i in 0 until intValue) {
            arrayList.add(0.0f)
        }
        maxColumnWidths = arrayList
        for (columns in rows) {
            var i2 = 0
            for (next in columns.columns) {
                val i3 = i2 + 1

                val textWidth: Float = Utils.INSTANCE.getTextWidth(
                    (next as Spanned).toString(),
                    fontSize.toFloat(),
                    font
                )
                if (textWidth > maxColumnWidths[i2]) {
                    maxColumnWidths[i2] = textWidth
                }
                i2 = i3
            }
        }
    }
    companion object {

    }
}