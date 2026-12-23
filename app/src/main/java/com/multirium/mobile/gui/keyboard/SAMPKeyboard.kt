package com.multirium.mobile.gui.keyboard
// TODO: by viski
import android.annotation.SuppressLint
import android.os.Handler
import android.os.Looper
import android.text.Editable
import android.text.TextWatcher
import android.view.MotionEvent
import android.view.View
import android.view.ViewGroup
import android.widget.Button
import androidx.constraintlayout.widget.ConstraintLayout
import androidx.constraintlayout.widget.ConstraintSet
import androidx.core.view.isVisible
import com.multirium.mobile.R
import com.multirium.mobile.core.Samp.activity
import com.multirium.mobile.databinding.SampKeyboardLayoutBinding
import com.multirium.mobile.gui.keyboard.adapter.CommandAdapter
import com.multirium.mobile.gui.util.CustomEditText
import kotlin.jvm.internal.Intrinsics
import kotlin.math.max
import kotlin.math.min


// TODO: by viski
class SAMPKeyboard(var customEditText: CustomEditText?) {
    var binding: SampKeyboardLayoutBinding =
        SampKeyboardLayoutBinding.inflate(activity.layoutInflater)
    private var currentLayout = "en"
    val repeatUpdateHandler: Handler
    private val repeatUpdateTask: Runnable
    val repeatInterval: Long
    private var isCaps = true
    private val initialDelay: Long
    var currentCommand: String? = null
    lateinit var onClickEnter: Function0<Unit>
    var onDismiss: Runnable? = null
    private var keyboardOpen = false

    private val messageHistory: MutableList<String> = mutableListOf()
    private var historyDraft = ""

    var currentHistoryIndex = -1

    val commandAdapter: CommandAdapter
    var isLockedUpperCase: Boolean = false
    var isUpperCase: Boolean = false

    fun searchCommands(str: String): MutableList<CommandInfo> {
        val prefs = activity.getSharedPreferences("lr_chat_settings", android.content.Context.MODE_PRIVATE)
        if (!prefs.getBoolean("chat.commandHelper", true) || !str.startsWith("/") || str.contains(' ')) return mutableListOf()
        return StaticServerCommands.INSTANCE.staticServerCommands.filter {
            !it.isAdmin && it.name.startsWith(str, ignoreCase = true)
        }.take(12).toMutableList()
    }

    fun refreshChatSuggestions() {
        val items = searchCommands(binding.keyboardInput.text.toString())
        commandAdapter.submitList(items)
        binding.commandRc.visibility = if (items.isEmpty()) View.GONE else View.VISIBLE
        updateTextAndPosition(binding.keyboardInput.text.toString())
    }

    fun clear() {
        binding.keyboardInput.text.clear()
    }

    val view: ViewGroup
        get() {
            val root = binding.root
            Intrinsics.checkNotNullExpressionValue(root, "getRoot(...)")
            return root
        }

    // The reference keyboard uses four full-width rows. Lay out each visible key by
    // normalized coordinates instead of depending on device-specific sdp resources.
    private fun configureKeys(language: String) {
        val rows = when (language) {
            "en" -> listOf("qwertyuiop", "asdfghjkl", "zxcvbnm")
            "num" -> listOf("1234567890", "@#\$%&*()-_", ".:;+=<>[]")
            else -> listOf("йцукенгшщзх", "фывапролджэ", "ячсмитьбю")
        }
        val keys = listOf(
            binding.btn1, binding.btn2, binding.btn3, binding.btn4, binding.btn5,
            binding.btn6, binding.btn7, binding.btn8, binding.btn9, binding.btn10, binding.btn11,
            binding.btn12, binding.btn13, binding.btn14, binding.btn15, binding.btn16,
            binding.btn17, binding.btn18, binding.btn19, binding.btn20, binding.btn21, binding.btn22,
            binding.btn24, binding.btn25, binding.btn26, binding.btn27, binding.btn28,
            binding.btn29, binding.btn30, binding.btn31, binding.btn32
        )
        val cs = ConstraintSet()
        cs.clone(binding.keyboardBg)
        fun place(v: View, row: Int, left: Float, right: Float) {
            val id = v.id
            val gap = .002f
            val w = right - left - 2 * gap
            val h = .216f
            val top = .032f + row * .244f
            cs.clear(id)
            cs.connect(id, ConstraintSet.LEFT, ConstraintSet.PARENT_ID, ConstraintSet.LEFT)
            cs.connect(id, ConstraintSet.RIGHT, ConstraintSet.PARENT_ID, ConstraintSet.RIGHT)
            cs.connect(id, ConstraintSet.TOP, ConstraintSet.PARENT_ID, ConstraintSet.TOP)
            cs.connect(id, ConstraintSet.BOTTOM, ConstraintSet.PARENT_ID, ConstraintSet.BOTTOM)
            cs.constrainWidth(id, 0)
            cs.constrainHeight(id, 0)
            cs.constrainPercentWidth(id, w)
            cs.constrainPercentHeight(id, h)
            cs.setHorizontalBias(id, ((left + gap) / (1f - w)).coerceIn(0f,1f))
            cs.setVerticalBias(id, top / (1f - h))
            cs.setVisibility(id, View.VISIBLE)
        }
        val offsets = listOf(0, 11, 22)
        val counts = listOf(11, 11, 9)
        for (row in rows.indices) {
            val chars = rows[row]
            val first = offsets[row]
            for (i in 0 until counts[row]) {
                val key = keys[first+i]
                if (i >= chars.length) { cs.setVisibility(key.id, View.GONE); continue }
                key.text = chars[i].toString()
                val edge = when (row) {
                    0 -> 0f
                    1 -> if (language == "en") .05f else 0f
                    else -> if (language == "en") .15f else .09f
                }
                val step = (1f - 2f*edge) / chars.length
                place(key,row,edge+i*step,edge+(i+1)*step)
            }
        }
        val edge = if (language == "en") .15f else .09f
        place(binding.btn23,2,0f,edge)
        place(binding.btn33,2,1f-edge,1f)
        val bottom = listOf(binding.btn34,binding.btn35,binding.btn36,binding.btn37,binding.btn38,binding.btn39,binding.btn40)
        val edges = floatArrayOf(0f,.10f,.20f,.30f,.70f,.80f,.90f,1f)
        bottom.forEachIndexed { i, v -> place(v,3,edges[i],edges[i+1]) }
        binding.btn34.text = "/"
        binding.btn35.text = ","
        binding.btn38.text = "?"
        binding.btn39.text = "!"
        cs.applyTo(binding.keyboardBg)
        updateKeyTexts()
    }
    private fun applyEnglishLayout() = configureKeys("en")
    private fun applyRussianLayout() = configureKeys("ru")
    private fun applyNumbersLayout() = configureKeys("num")

    // Chat field follows the saved editor placement, but remains above the key rows.
    fun setChatPlacement(x: Float, y: Float, width: Float) {
        val w = width.coerceIn(.25f,.90f)
        val left = x.coerceIn(0f,1f-w)
        val top = y.coerceIn(.01f,.365f)
        val cs = ConstraintSet()
        cs.clone(binding.root)
        fun place(id: Int, l: Float, t: Float, ww: Float, hh: Float) {
            cs.clear(id)
            cs.connect(id,ConstraintSet.LEFT,ConstraintSet.PARENT_ID,ConstraintSet.LEFT)
            cs.connect(id,ConstraintSet.RIGHT,ConstraintSet.PARENT_ID,ConstraintSet.RIGHT)
            cs.connect(id,ConstraintSet.TOP,ConstraintSet.PARENT_ID,ConstraintSet.TOP)
            cs.connect(id,ConstraintSet.BOTTOM,ConstraintSet.PARENT_ID,ConstraintSet.BOTTOM)
            cs.constrainWidth(id,0); cs.constrainHeight(id,0)
            cs.constrainPercentWidth(id,ww); cs.constrainPercentHeight(id,hh)
            cs.setHorizontalBias(id,(l/(1f-ww)).coerceIn(0f,1f))
            cs.setVerticalBias(id,(t/(1f-hh)).coerceIn(0f,1f))
        }
        val hasBinder = binding.lrKeyboardBinder.visibility == View.VISIBLE
        val binderWidth = if (hasBinder) .042f else 0f
        val gap = if (hasBinder) .007f else 0f
        place(binding.keyboardInput.id,left,top,w-binderWidth-gap,.087f)
        if (hasBinder) place(binding.lrKeyboardBinder.id,left+w-binderWidth,top,binderWidth,.087f)
        // Parameter hint anchors to the input, not the keyboard panel.
        cs.clear(binding.followingText.id)
        cs.constrainWidth(binding.followingText.id,ConstraintSet.WRAP_CONTENT)
        cs.constrainHeight(binding.followingText.id,ConstraintSet.WRAP_CONTENT)
        cs.connect(binding.followingText.id,ConstraintSet.LEFT,binding.keyboardInput.id,ConstraintSet.LEFT)
        cs.connect(binding.followingText.id,ConstraintSet.TOP,binding.keyboardInput.id,ConstraintSet.TOP)
        cs.applyTo(binding.root)
    }

    private fun setupButtonListeners() {
        for (button in listOf(
            binding.btn1,
            binding.btn2,
            binding.btn3,
            binding.btn4,
            binding.btn5,
            binding.btn6,
            binding.btn7,
            binding.btn8,
            binding.btn9,
            binding.btn10,
            binding.btn11,
            binding.btn12,
            binding.btn13,
            binding.btn14,
            binding.btn15,
            binding.btn16,
            binding.btn17,
            binding.btn18,
            binding.btn19,
            binding.btn20,
            binding.btn21,
            binding.btn22,
            binding.btn24,
            binding.btn25,
            binding.btn26,
            binding.btn27,
            binding.btn28,
            binding.btn29,
            binding.btn30,
            binding.btn31,
            binding.btn32,
            binding.btn34,
            binding.btn35, binding.btn38, binding.btn39
        )) {
            button.setOnTouchListener { view: View, motionEvent: MotionEvent ->
                val result = setupButton(view, button, motionEvent)
                if (motionEvent.action == MotionEvent.ACTION_UP) {
                    view.performClick()
                }
                result
            }
        }
        binding.btn33.setOnTouchListener { view: View, motionEvent: MotionEvent ->
            val result = this.setupButtonDelete(view, motionEvent)
            if (motionEvent.action == MotionEvent.ACTION_UP) {
                view.performClick()
            }
            result
        }
        binding.btn23.setOnClickListener { view: View ->
            this.setupButtonShift(
                view
            )
        }
        binding.btn37.setOnTouchListener { view: View, motionEvent: MotionEvent ->
            when (motionEvent.action) {
                MotionEvent.ACTION_DOWN -> {
                    this.addSpaceAtCursor()
                    view.isPressed = true
                    return@setOnTouchListener true
                }
                MotionEvent.ACTION_UP -> {
                    view.isPressed = false
                    return@setOnTouchListener true
                }
                MotionEvent.ACTION_CANCEL -> {
                    view.isPressed = false
                    return@setOnTouchListener true
                }
            }
            false
        }
        binding.btn40.setOnClickListener { view: View ->
            this.setupButtonSend(
                view
            )
        }
        binding.historyNext.setOnClickListener { view: View ->
            this.setupButtonHistoryDown(
                view
            )
        }
        binding.historyPrevious.setOnClickListener { view: View ->
            this.setupButtonHistoryUp(
                view
            )
        }
    }

    private fun setupButtonHistoryUp(view: View) {

        val editText = binding.keyboardInput

        /*val i = this.idSelectedHistoryTexts + 1
        if (i in HistoryTexts.indices && !HistoryTexts[i].isNullOrEmpty()) {
            this.idSelectedHistoryTexts = i
            editText.setText(HistoryTexts[i])
            editText.setSelection(editText.text.toString().length)
            editText.requestFocus()
        }*/

        if (currentHistoryIndex < messageHistory.size - 1) {
            if (currentHistoryIndex == -1) historyDraft = editText.text.toString()
            currentHistoryIndex++
            editText.setText(messageHistory[currentHistoryIndex])
            editText.setSelection(messageHistory[currentHistoryIndex].length)
        }

        view.isPressed = true
        view.postDelayed({ view.isPressed = false }, 80)
    }

    private fun setupButtonHistoryDown(view: View) {

        val editText = binding.keyboardInput

        if (currentHistoryIndex > 0) {
            currentHistoryIndex -= 1
            editText.setText(messageHistory[currentHistoryIndex])
            editText.setSelection(messageHistory[currentHistoryIndex].length)
        } else if (currentHistoryIndex == 0) {
            editText.setText(historyDraft)
            editText.setSelection(editText.length())
            currentHistoryIndex = -1
        }
        /*
                val i = this.idSelectedHistoryTexts - 1
                if (i >= -1) {
                    if (i == -1) {
                        editText.setText("")
                        this.idSelectedHistoryTexts = i
                    } else if (i in HistoryTexts.indices && !HistoryTexts[i].isNullOrEmpty()) {
                        this.idSelectedHistoryTexts = i
                        editText.setText(HistoryTexts[i])
                        editText.setSelection(editText.text.toString().length)
                    }
                }
        */
        view.isPressed = true
        view.postDelayed({ view.isPressed = false }, 80)
    }
    fun setupButtonSend(view: View) {

        var message = binding.keyboardInput.text.toString().trim()

        currentCommand?.let { command ->
            message = "$command $message"
        }

        val charSequence: CharSequence = message
        currentCommand = null

        if (customEditText != null) {
            customEditText?.setText(charSequence)
            customEditText?.setSelection(message.length)
        } else if (binding.keyboardInput.text.toString() != message) {
            binding.keyboardInput.setText(message)
        }
        onClickEnter.invoke()

        if (message.isNotEmpty()) {
            if (messageHistory.firstOrNull() != message) messageHistory.add(0, message)
            if (messageHistory.size > 60) messageHistory.removeAt(messageHistory.lastIndex)
            currentHistoryIndex = -1
            historyDraft = ""
        }

        binding.keyboardInput.text.clear()

        view.isPressed = true
        view.postDelayed({ view.isPressed = false }, 80)
    }

    private fun setupButtonSpace(view: View) {
        this.addSpaceAtCursor()
        view.isPressed = true
        view.postDelayed({ view.isPressed = false }, 80)
    }

    private fun setupButton(view: View, button: Button, motionEvent: MotionEvent): Boolean {
        when (motionEvent.action) {
            MotionEvent.ACTION_DOWN -> {
                this.onButtonClick(button)
                view.isPressed = true
                return true
            }
            MotionEvent.ACTION_UP -> {
                view.isPressed = false
                return true
            }
            MotionEvent.ACTION_CANCEL -> {
                view.isPressed = false
                return true
            }
        }
        return false
    }

    private fun addSpaceAtCursor() {
        val field = binding.keyboardInput
        val start = min(field.selectionStart,field.selectionEnd).coerceIn(0,field.length())
        val end = max(field.selectionStart,field.selectionEnd).coerceIn(start,field.length())
        field.text.replace(start,end," ")
        field.setSelection((start+1).coerceAtMost(field.length()))
    }

    private fun onButtonClick(button: Button) {
        val min = min(
            binding.keyboardInput.selectionStart.toDouble(),
            binding.keyboardInput.selectionEnd.toDouble()
        ).toInt().coerceIn(0,binding.keyboardInput.length())
        val max = max(
            binding.keyboardInput.selectionStart.toDouble(),
            binding.keyboardInput.selectionEnd.toDouble()
        ).toInt().coerceIn(min,binding.keyboardInput.length())
        val obj = button.text.toString()
        binding.keyboardInput.text.replace(min, max, obj)
        binding.keyboardInput.setSelection((min + obj.length).coerceAtMost(binding.keyboardInput.length()))
    }

    private fun setupButtonDelete(view: View, motionEvent: MotionEvent): Boolean {
        // Intrinsics.checkNotNullParameter(this, "this$0")

        val action = motionEvent.action
        if (action == MotionEvent.ACTION_DOWN) {
            binding.btn33.isPressed = true
            this.deleteTextAtCursor()
            repeatUpdateHandler.postDelayed(this.repeatUpdateTask, this.initialDelay)
            view.isPressed = true
            return true
        } else if (action == MotionEvent.ACTION_UP || action == MotionEvent.ACTION_CANCEL) {
            binding.btn33.isPressed = false
            repeatUpdateHandler.removeCallbacks(this.repeatUpdateTask)
            view.isPressed = false
            return true
        }
        return false
    }


    init {
        // Disable focus BEFORE attaching: a newly inflated hidden EditText must
        // never become the target of hardware input during game initialization.
        binding.root.descendantFocusability = ViewGroup.FOCUS_BLOCK_DESCENDANTS
        binding.root.visibility = View.GONE
        binding.keyboardInput.isFocusableInTouchMode = false
        binding.keyboardInput.isFocusable = false
        binding.keyboardInput.isEnabled = false
        activity.addContentView(binding.root, ConstraintLayout.LayoutParams(-1, -1))

        val commandAdapter2 = CommandAdapter()
        this.commandAdapter = commandAdapter2
        binding.commandRc.adapter = commandAdapter2
        commandAdapter2.setOnCommandClick { commandInfo: CommandInfo ->
            Intrinsics.checkNotNullParameter(commandInfo, "commandInfo")
            binding.followingText.text = commandInfo.props
            val editText = binding.keyboardInput
            Intrinsics.checkNotNullExpressionValue(editText, "input")
            editText.setText(commandInfo.name)
            editText.setSelection(commandInfo.name.length)
            Unit
        }
        binding.keyboardInput.addTextChangedListener(object : TextWatcher {
            override fun beforeTextChanged(s: CharSequence, start: Int, count: Int, after: Int) {}

            override fun onTextChanged(s: CharSequence, start: Int, before: Int, count: Int) {}

            override fun afterTextChanged(editable: Editable) {
                refreshChatSuggestions()
                if (isLockedUpperCase && !isCaps) {
                    isUpperCase = false
                    updateKeyTexts()
                    binding.btn23.setImageResource(R.drawable.lr_kb_shift)
                }
                if(customEditText == null) {
                    binding.keyboardInput.post {
                        updateTextAndPosition(editable.toString())
                    }
                }
            }
        })

        this.currentHistoryIndex = -1
        this.initialDelay = 500
        this.repeatInterval = 50
        this.repeatUpdateHandler = Handler(Looper.getMainLooper())
        this.repeatUpdateTask = object : Runnable {
            override fun run() {
                if (binding.btn33.isPressed) {
                    deleteTextAtCursor()
                    repeatUpdateHandler.postDelayed(this, repeatInterval)
                }
            }
        }
        switchLanguage(this.currentLayout)
        setupLanguageToggleButton()
        setupButtonListeners()
        toggleCapsLock()
        binding.keyboardInput.showSoftInputOnFocus = false
        val sfId = activity.resources.getIdentifier("sfprodisplaymedium", "font", activity.packageName)
        val keyFont = try {
            if (sfId == 0) null else androidx.core.content.res.ResourcesCompat.getFont(activity, sfId)
        } catch (_: Exception) { null }
        if (keyFont != null) {
            for (i in 0 until binding.keyboardBg.childCount) {
                val key = binding.keyboardBg.getChildAt(i)
                if (key is Button) key.typeface = keyFont
            }
        }
        setChatPlacement(.28f,.3075f,.52f)
        binding.root.addOnLayoutChangeListener { _, _, _, _, _, _, _, _, _ ->
            val h = binding.root.height
            if (h > 0) {
                val px = h * .053f
                for (i in 0 until binding.keyboardBg.childCount) {
                    val key = binding.keyboardBg.getChildAt(i)
                    if (key is Button) key.setTextSize(android.util.TypedValue.COMPLEX_UNIT_PX, px)
                    else if (key is android.widget.ImageButton && key != binding.btn37) {
                        val pad = (h * .023f).toInt().coerceAtLeast(1)
                        key.setPadding(pad,pad,pad,pad)
                    }
                }
                binding.keyboardInput.setTextSize(android.util.TypedValue.COMPLEX_UNIT_PX,h*.037f)
            }
        }
        binding.exitZone.setOnClickListener {
            onDismiss?.run() ?: setUIVisible(false)
        }
    }

    fun destroy() {
        repeatUpdateHandler.removeCallbacksAndMessages(null)
    }

    private fun setupButtonShift(view: View) {
        this.toggleCapsLock()
        view.isPressed = true
        view.postDelayed({ view.isPressed = false }, 80)
    }

    private fun toggleCapsLock() {
        this.isCaps = !this.isCaps
        updateKeyTexts()
    }

    private fun updateKeyTexts() {
        val buttons = listOf(
            binding.btn1, binding.btn2, binding.btn3, binding.btn4,
            binding.btn5, binding.btn6, binding.btn7, binding.btn8,
            binding.btn9, binding.btn10, binding.btn11, binding.btn12,
            binding.btn13, binding.btn14, binding.btn15, binding.btn16,
            binding.btn17, binding.btn18, binding.btn19, binding.btn20,
            binding.btn21, binding.btn22, binding.btn24, binding.btn25,
            binding.btn26, binding.btn27, binding.btn28, binding.btn29,
            binding.btn30, binding.btn31, binding.btn32
        )

        buttons.forEach { button ->
            button.isAllCaps = isCaps
            button.text = if (isCaps) button.text.toString().uppercase() else button.text.toString().lowercase()
        }

        binding.btn23.setImageResource(
            if (isCaps) R.drawable.lr_kb_shift_caps
            else R.drawable.lr_kb_shift
        )
    }

    fun deleteTextAtCursor() {
        val selectionStart = binding.keyboardInput.selectionStart.coerceIn(0,binding.keyboardInput.length())
        val selectionEnd = binding.keyboardInput.selectionEnd.coerceIn(0,binding.keyboardInput.length())
        if (selectionStart != selectionEnd) {
            binding.keyboardInput.text.delete(
                min(
                    selectionStart.toDouble(),
                    selectionEnd.toDouble()
                ).toInt(), max(selectionStart.toDouble(), selectionEnd.toDouble()).toInt()
            )
        } else if (selectionStart > 0) {
            binding.keyboardInput.text.delete(selectionStart - 1, selectionStart)
        }
    }

    private fun setupLanguageToggleButton() {
        binding.btn36.setOnClickListener {
            currentLayout = when (currentLayout) {
                "en" -> {
                    applyNumbersLayout()
                    "num"
                }
                "ru" -> {
                    applyEnglishLayout()
                    "en"
                }
                "num" -> {
                    applyRussianLayout()
                    "ru"
                }
                else -> {
                    applyRussianLayout()
                    "ru"
                }
            }
        }
    }

    private fun switchLanguage(str: String) {
        val hashCode = str.hashCode()
        if (hashCode != 3241) {
            if (hashCode != 3651) {
                if (hashCode == 109446 && str == "num") {
                    applyNumbersLayout()
                }
            } else if (str == "ru") {
                applyRussianLayout()
            }
        } else if (str == "en") {
            applyEnglishLayout()
        }
    }

    fun show() {
        setUIVisible(true)
    }

    fun request() {
        binding.root.requestLayout()
    }

    fun hide() {
        setUIVisible(false)
    }

    fun setUIVisible(toggle: Boolean) {
        val root = binding.root
        val input = binding.keyboardInput
        val previouslyOpen = keyboardOpen
        val previousFocus = activity.currentFocus
        val ownedFocus = root.hasFocus()
        keyboardOpen = toggle
        customEditText?.isKeyBoardShowS = toggle

        // Avoid an old fade-out callback hiding a freshly reopened keyboard.
        root.animate().setListener(null)
        root.animate().cancel()
        if (toggle) {
            root.descendantFocusability = ViewGroup.FOCUS_AFTER_DESCENDANTS
            input.isEnabled = true
            input.isFocusable = true
            input.isFocusableInTouchMode = true
            root.alpha = 1f
            root.visibility = View.VISIBLE
            input.requestFocus()
            input.setSelection(input.length())
            refreshChatSuggestions()
            return
        }
        repeatUpdateHandler.removeCallbacks(repeatUpdateTask)
        binding.btn33.isPressed = false
        // Block the whole subtree before clearing focus. GONE is synchronous;
        // an invisible fading EditText must not be eligible for WASD input.
        root.descendantFocusability = ViewGroup.FOCUS_BLOCK_DESCENDANTS
        input.isFocusableInTouchMode = false
        input.isFocusable = false
        input.isEnabled = false
        input.clearFocus()
        root.visibility = View.GONE
        root.alpha = 1f
        if (customEditText == null && (ownedFocus || (previouslyOpen && previousFocus == null))) {
            activity.findViewById<View>(R.id.main_sv)?.requestFocus()
        }
    }

    fun updateTextAndPosition(str: String) {
        val editText = binding.keyboardInput
        val textView = binding.followingText

        if (!activity.getSharedPreferences("lr_chat_settings", android.content.Context.MODE_PRIVATE).getBoolean("chat.commandHelper", true)) {
            textView.visibility = View.GONE
            return
        }
        val regex = Regex("\\s+")
        val list = regex.split(str.trim().toString())
            .filter { it.isNotEmpty() }

        if (list.isNotEmpty()) {
            val firstWord = list.first()
            val remainingWords = if (list.size > 1) list.drop(1) else emptyList()

            val commandInfo = StaticServerCommands.INSTANCE.staticServerCommands.find { !it.isAdmin && it.name.equals(firstWord, ignoreCase = true) }

            if (commandInfo != null) {
                var extractParams = extractParams(commandInfo.props)

                if (remainingWords.isNotEmpty()) {
                    extractParams = extractParams.drop(remainingWords.size)
                }

                if (extractParams.isNotEmpty()) {
                    val ok = extractParams.joinToString(
                        separator = " ",
                        prefix = "",
                        postfix = "",
                        transform = { "[${it}]" }
                    )
                    textView.text = ok
                    textView.visibility = View.VISIBLE
                } else {
                    textView.visibility = View.GONE
                }
            } else {
                textView.visibility = View.GONE
            }
        } else {
            textView.visibility = View.GONE
        }

        updateTextViewPosition(editText.selectionStart)
    }

    private fun extractParams(str: String): List<String> {
        val regex = Regex("\\[([^\\]]+)\\]")
        return regex.findAll(str)
            .map { it.groupValues[1] }
            .toList()
    }

    @SuppressLint("UseKtx")
    private fun updateTextViewPosition(cursorPosition: Int) {
        val editText = binding.keyboardInput
        val textView = binding.followingText

        if (cursorPosition > 0 && textView.isVisible) {
            val layout = editText.layout ?: return
            val lineForOffset = layout.getLineForOffset(cursorPosition)
            val lineBaseline = layout.getLineBaseline(lineForOffset)
            val lineAscent = layout.getLineAscent(lineForOffset)
            var primaryHorizontal = layout.getPrimaryHorizontal(cursorPosition)
            val verticalOffset = (editText.paddingTop + lineBaseline + lineAscent).toFloat()
            val text = editText.text

            if (text?.isNotEmpty() == true && text.last() != ' ') {
                primaryHorizontal += layout.paint.measureText(" ")
            }

            textView.translationX = (editText.paddingLeft + primaryHorizontal - editText.scrollX).coerceIn(0f, (editText.width - textView.width).coerceAtLeast(0).toFloat())
            textView.translationY = verticalOffset
        }
    }

    fun cleanup() {
        // binding.keyboardInput.removeTextChangedListener()
        repeatUpdateHandler.removeCallbacksAndMessages(null)
    }
}