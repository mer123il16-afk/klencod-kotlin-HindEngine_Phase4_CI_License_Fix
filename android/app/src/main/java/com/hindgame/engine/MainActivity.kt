package com.hindgame.engine

import android.app.Activity
import android.app.AlertDialog
import android.content.Intent
import android.content.res.Configuration
import android.net.Uri
import android.provider.OpenableColumns
import android.graphics.Color
import android.graphics.Typeface
import android.os.Bundle
import android.text.InputType
import android.view.Gravity
import android.view.MotionEvent
import android.view.View
import android.view.inputmethod.EditorInfo
import android.widget.Button
import android.widget.CheckBox
import android.widget.EditText
import android.widget.FrameLayout
import android.widget.HorizontalScrollView
import android.widget.LinearLayout
import android.widget.ScrollView
import android.widget.TextView
import org.json.JSONArray
import org.json.JSONObject
import java.io.File
import kotlin.math.abs

/**
 * محرر HIND ENGINE — المرحلة 2.
 * كل المنطق في نواة C++ (HindNative.api). هذه الواجهة تعرض وتنقل اللمس فقط.
 */
class MainActivity : Activity() {
    private val bg = Color.parseColor("#121212")
    private val panelBg = Color.parseColor("#1E1E1E")
    private val orange = Color.parseColor("#FF7A00")
    private val grey = Color.parseColor("#777777")

    private lateinit var toolbar: LinearLayout
    private lateinit var message: TextView
    private lateinit var body: LinearLayout
    private lateinit var sceneBox: FrameLayout
    private lateinit var panelBox: LinearLayout
    private lateinit var tabsRow: LinearLayout
    private lateinit var content: ScrollView
    private lateinit var scene: SceneView

    private var status = JSONObject()
    private var layoutJson = JSONObject()
    private var dragFraction = 0.55f

    private val projectDir by lazy { File(getExternalFilesDir(null) ?: filesDir, "Projects/Demo") }
    private fun dp(v: Int) = (v * resources.displayMetrics.density).toInt()
    private fun portrait() = resources.configuration.orientation != Configuration.ORIENTATION_LANDSCAPE

    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        openOrCreateProject()
        buildUi()
        refreshAll()
    }

    override fun onConfigurationChanged(newConfig: Configuration) {
        super.onConfigurationChanged(newConfig)
        buildUi()
        refreshAll()
    }

    private fun openOrCreateProject() {
        val exists = File(projectDir, "project.hind.json").exists()
        val r = if (exists) HindNative.api("project.open", JSONObject().put("path", projectDir.absolutePath))
        else HindNative.api("project.create", JSONObject().put("path", projectDir.absolutePath).put("name", "Demo"))
        if (!r.optBoolean("ok")) pendingMessage = r.optString("error")
    }
    private var pendingMessage: String? = null

    // ------------------------------------------------------------------ البناء
    private fun buildUi() {
        layoutJson = HindNative.api("layout.get").optJSONObject("layout") ?: JSONObject()
        Strings.lang = layoutJson.optString("language", "ar")
        dragFraction = layoutJson.optDouble("sceneFraction", 0.55).toFloat()

        val root = LinearLayout(this).apply {
            orientation = LinearLayout.VERTICAL
            setBackgroundColor(bg)
            layoutDirection = if (Strings.lang == "ar") View.LAYOUT_DIRECTION_RTL else View.LAYOUT_DIRECTION_LTR
        }
        toolbar = LinearLayout(this).apply { orientation = LinearLayout.HORIZONTAL }
        root.addView(HorizontalScrollView(this).apply { addView(toolbar); setBackgroundColor(panelBg) })
        message = TextView(this).apply { setTextColor(Color.LTGRAY); textSize = 12f; setPadding(dp(8), dp(2), dp(8), dp(2)) }
        root.addView(message)

        body = LinearLayout(this).apply {
            orientation = if (portrait()) LinearLayout.VERTICAL else LinearLayout.HORIZONTAL
            layoutDirection = View.LAYOUT_DIRECTION_LTR  // ترتيب المشهد/اللوحات ثابت
        }
        scene = SceneView(this) { refreshAll() }
        sceneBox = FrameLayout(this).apply { addView(scene, FrameLayout.LayoutParams(-1, -1)) }
        val splitter = View(this).apply { setBackgroundColor(orange) }
        panelBox = LinearLayout(this).apply { orientation = LinearLayout.VERTICAL; setBackgroundColor(panelBg) }
        tabsRow = LinearLayout(this).apply { orientation = LinearLayout.HORIZONTAL }
        content = ScrollView(this)
        panelBox.addView(HorizontalScrollView(this).apply { addView(tabsRow) })
        panelBox.addView(content, LinearLayout.LayoutParams(-1, 0, 1f))

        val thick = dp(10)
        body.addView(sceneBox, if (portrait()) LinearLayout.LayoutParams(-1, 0, dragFraction) else LinearLayout.LayoutParams(0, -1, dragFraction))
        body.addView(splitter, if (portrait()) LinearLayout.LayoutParams(-1, thick) else LinearLayout.LayoutParams(thick, -1))
        body.addView(panelBox, if (portrait()) LinearLayout.LayoutParams(-1, 0, 1f - dragFraction) else LinearLayout.LayoutParams(0, -1, 1f - dragFraction))
        root.addView(body, LinearLayout.LayoutParams(-1, 0, 1f))
        setContentView(root)

        splitter.setOnTouchListener { _, e ->
            when (e.actionMasked) {
                MotionEvent.ACTION_MOVE, MotionEvent.ACTION_UP -> {
                    val loc = IntArray(2)
                    body.getLocationOnScreen(loc)
                    val f = if (portrait()) (e.rawY - loc[1]) / body.height else (e.rawX - loc[0]) / body.width
                    dragFraction = f.coerceIn(0.25f, 0.8f)
                    (sceneBox.layoutParams as LinearLayout.LayoutParams).weight = dragFraction
                    (panelBox.layoutParams as LinearLayout.LayoutParams).weight = 1f - dragFraction
                    body.requestLayout()
                    if (e.actionMasked == MotionEvent.ACTION_UP) call("layout.setSceneFraction", JSONObject().put("value", dragFraction.toDouble()))
                }
            }
            true
        }
        pendingMessage?.let { message.text = it; pendingMessage = null }
    }

    private fun btn(text: String, enabled: Boolean = true, highlight: Boolean = false, onClick: () -> Unit) = Button(this).apply {
        this.text = text
        isEnabled = enabled
        setTextColor(if (!enabled) grey else if (highlight) Color.BLACK else orange)
        setBackgroundColor(if (highlight) orange else Color.parseColor("#2A2A2A"))
        setPadding(dp(10), 0, dp(10), 0)
        minWidth = 0; minimumWidth = 0
        layoutParams = LinearLayout.LayoutParams(-2, dp(44)).apply { setMargins(dp(2), dp(2), dp(2), dp(2)) }
        setOnClickListener { onClick() }
    }

    /** ينفذ أمراً ويعرض الخطأ إن وُجد ثم يحدّث الواجهة. */
    private fun call(cmd: String, args: JSONObject = JSONObject(), refresh: Boolean = true): JSONObject {
        val r = HindNative.api(cmd, args)
        message.text = if (r.optBoolean("ok")) "" else r.optString("error")
        if (refresh) refreshAll()
        return r
    }

    // ------------------------------------------------------------------ التحديث
    private fun refreshAll() {
        status = HindNative.api("status")
        refreshToolbar()
        refreshTabs()
        refreshContent()
        scene.invalidate()
    }

    private fun refreshToolbar() {
        toolbar.removeAllViews()
        val has = status.optBoolean("hasProject")
        val tool = status.optString("tool")
        val sel = status.optInt("selectionCount") > 0
        fun toolBtn(name: String, key: String) = btn(Strings.t(key), has, tool == name) { call("setTool", JSONObject().put("tool", name)) }
        toolbar.addView(toolBtn("move", "move")); toolbar.addView(toolBtn("rotate", "rotate")); toolbar.addView(toolBtn("scale", "scale"))
        toolbar.addView(btn(Strings.t("snap"), has, status.optBoolean("snap")) {
            call("setSnap", JSONObject().put("enabled", !status.optBoolean("snap")))
        })
        toolbar.addView(btn(Strings.t("undo"), status.optBoolean("canUndo")) { call("undo") })
        toolbar.addView(btn(Strings.t("redo"), status.optBoolean("canRedo")) { call("redo") })
        toolbar.addView(btn(Strings.t("add"), has) { call("create", JSONObject().put("name", Strings.t("newObject"))) })
        toolbar.addView(btn(Strings.t("duplicate"), sel) { call("duplicate") })
        toolbar.addView(btn(Strings.t("delete"), sel) { call("delete") })
        toolbar.addView(btn(Strings.t("focus"), has) { call("camera.focus") })
        val dirty = status.optBoolean("dirty")
        toolbar.addView(btn(Strings.t("save") + if (dirty) " ●" else "", has, dirty) {
            val r = call("project.save"); if (r.optBoolean("ok")) message.text = Strings.t("saved")
        })
        toolbar.addView(btn(Strings.t("lang")) {
            call("layout.setLanguage", JSONObject().put("language", if (Strings.lang == "ar") "en" else "ar"), refresh = false)
            buildUi(); refreshAll()
        })
    }

    private fun panelIds(): List<String> {
        val out = ArrayList<String>()
        val arr = layoutJson.optJSONArray("panels") ?: return listOf("hierarchy", "inspector", "project", "console")
        for (i in 0 until arr.length()) {
            val p = arr.getJSONObject(i)
            if (p.optBoolean("visible", true)) out.add(p.getString("id"))
        }
        return out
    }
    private var active = "hierarchy"

    private fun refreshTabs() {
        layoutJson = HindNative.api("layout.get").optJSONObject("layout") ?: layoutJson
        val ids = panelIds()
        if (active !in ids && ids.isNotEmpty()) active = ids[0]
        tabsRow.removeAllViews()
        for (id in ids) tabsRow.addView(btn(Strings.t(id), true, id == active) {
            active = id
            call("layout.setActive", JSONObject().put("id", id), refresh = false)
            refreshTabs(); refreshContent()
        })
    }

    private fun refreshContent() {
        content.removeAllViews()
        val col = LinearLayout(this).apply { orientation = LinearLayout.VERTICAL; setPadding(dp(8), dp(4), dp(8), dp(8)) }
        content.addView(col)
        if (!status.optBoolean("hasProject")) { col.addView(label(message.text.toString().ifEmpty { Strings.t("empty") })); return }
        when (active) {
            "hierarchy" -> buildHierarchy(col)
            "inspector" -> buildInspector(col)
            "project" -> buildProject(col)
            "console" -> buildConsole(col)
        }
    }

    private fun label(t: String, color: Int = Color.WHITE, size: Float = 14f, bold: Boolean = false) = TextView(this).apply {
        text = t; setTextColor(color); textSize = size; setPadding(0, dp(4), 0, dp(4))
        if (bold) typeface = Typeface.DEFAULT_BOLD
    }

    // --------------------------------------------------------------- Hierarchy
    private fun buildHierarchy(col: LinearLayout) {
        val nodes = HindNative.api("hierarchy").optJSONArray("nodes") ?: JSONArray()
        if (nodes.length() == 0) col.addView(label(Strings.t("empty"), grey))
        for (i in 0 until nodes.length()) {
            val n = nodes.getJSONObject(i)
            val id = n.getString("id")
            val prefix = "    ".repeat(n.optInt("depth")) + (if (n.optInt("children") > 0) "▾ " else "• ")
            val row = label(prefix + n.optString("name"), if (!n.optBoolean("active")) grey else Color.WHITE, 16f)
            row.setPadding(dp(4), dp(10), dp(4), dp(10))
            if (n.optBoolean("selected")) row.setBackgroundColor(Color.parseColor("#4A2A00"))
            row.setOnClickListener { call("select", JSONObject().put("id", id)) }
            row.setOnLongClickListener { objectMenu(id, n.optString("name")); true }
            col.addView(row)
        }
    }

    private fun objectMenu(id: String, name: String) {
        val items = arrayOf(Strings.t("rename"), Strings.t("addChild"), Strings.t("toRoot"), Strings.t("toggle"))
        AlertDialog.Builder(this).setTitle(name).setItems(items) { _, which ->
            when (which) {
                0 -> askText(Strings.t("rename"), name) { call("rename", JSONObject().put("id", id).put("name", it)) }
                1 -> call("create", JSONObject().put("name", Strings.t("newObject")).put("parent", id))
                2 -> call("reparent", JSONObject().put("id", id).put("parent", ""))
                3 -> {
                    val cur = HindNative.api("inspector", JSONObject().put("id", id)).optBoolean("active", true)
                    call("setActive", JSONObject().put("id", id).put("active", !cur))
                }
            }
        }.show()
    }

    private fun askText(title: String, initial: String, onOk: (String) -> Unit) {
        val input = EditText(this).apply { setText(initial); setSelection(initial.length) }
        AlertDialog.Builder(this).setTitle(title).setView(input)
            .setPositiveButton(Strings.t("ok")) { _, _ -> onOk(input.text.toString().trim()) }
            .setNegativeButton(Strings.t("cancel"), null).show()
    }

    // --------------------------------------------------------------- Inspector
    private fun buildInspector(col: LinearLayout) {
        val r = HindNative.api("inspector")
        if (!r.optBoolean("ok")) { col.addView(label(Strings.t("none"), grey)); return }
        val id = r.getString("id")

        col.addView(label(Strings.t("name"), orange, 12f))
        col.addView(textField(r.optString("name")) { v -> if (v.isNotEmpty()) call("rename", JSONObject().put("id", id).put("name", v)) })
        col.addView(CheckBox(this).apply {
            text = Strings.t("active"); setTextColor(Color.WHITE); isChecked = r.optBoolean("active", true)
            setOnCheckedChangeListener { _, c -> call("setActive", JSONObject().put("id", id).put("active", c)) }
        })

        val t = r.getJSONObject("transform")
        fun vecRow(title: String, key: String) {
            col.addView(label(title, orange, 12f))
            col.addView(vecFields(t.getJSONArray(key)) { arr -> call("setTransform", JSONObject().put("id", id).put(key, arr)) })
        }
        vecRow(Strings.t("position"), "position")
        vecRow(Strings.t("rotation"), "rotationEuler")
        vecRow(Strings.t("scaleLbl"), "scale")

        val comps = r.optJSONArray("components") ?: JSONArray()
        for (i in 0 until comps.length()) {
            val c = comps.getJSONObject(i)
            val index = c.getInt("index")
            val head = LinearLayout(this).apply { orientation = LinearLayout.HORIZONTAL; gravity = Gravity.CENTER_VERTICAL }
            head.addView(label(c.getString("type"), Color.WHITE, 16f, true), LinearLayout.LayoutParams(0, -2, 1f))
            head.addView(btn(Strings.t("remove")) { call("removeComponent", JSONObject().put("id", id).put("index", index)) })
            col.addView(head)
            val data = c.getJSONObject("data")
            val keys = data.keys()
            while (keys.hasNext()) {
                val k = keys.next()
                addDataField(col, id, index, data, k)
            }
        }
        val addable = r.optJSONArray("addable") ?: JSONArray()
        col.addView(btn(Strings.t("addComponent")) {
            val names = Array(addable.length()) { addable.getString(it) }
            AlertDialog.Builder(this).setTitle(Strings.t("addComponent")).setItems(names) { _, w ->
                call("addComponent", JSONObject().put("id", id).put("type", names[w]))
            }.show()
        })
    }

    /** يبني حقلاً لقيمة خاصية مكوّن حسب نوعها، ويرسل التعديل كاملاً للنواة (تتحقق منه وتتراجع عند الخطأ). */
    private fun addDataField(col: LinearLayout, id: String, index: Int, data: JSONObject, key: String) {
        fun commit(newValue: Any) {
            val copy = JSONObject(data.toString())
            copy.put(key, newValue)
            call("setComponent", JSONObject().put("id", id).put("index", index).put("data", copy))
        }
        col.addView(label(key, Color.LTGRAY, 12f))
        when (val v = data.get(key)) {
            is Boolean -> col.addView(CheckBox(this).apply {
                setTextColor(Color.WHITE); isChecked = v
                setOnCheckedChangeListener { _, c -> commit(c) }
            })
            is Number -> col.addView(numField(v.toDouble()) { commit(it) })
            is String -> col.addView(textField(v) { commit(it) })
            is JSONArray -> if (v.length() == 3) col.addView(vecFields(v) { commit(it) }) else col.addView(label(v.toString(), grey))
            else -> col.addView(label(v.toString(), grey))
        }
    }

    private fun fmt(d: Double): String {
        val s = String.format(java.util.Locale.US, "%.4f", d).trimEnd('0').trimEnd('.')
        return if (s.isEmpty() || s == "-") "0" else s
    }

    private fun styleField(e: EditText) {
        e.setTextColor(Color.WHITE); e.setBackgroundColor(Color.parseColor("#2A2A2A")); e.setPadding(dp(8), dp(8), dp(8), dp(8))
        e.imeOptions = EditorInfo.IME_ACTION_DONE; e.setSingleLine(true)
    }

    /** حقل يُثبَّت عند «تم» أو فقدان التركيز، وفقط إذا تغيّرت القيمة. */
    private fun commitOnDone(e: EditText, original: String, onCommit: (String) -> Unit) {
        var last = original
        val doIt = {
            val now = e.text.toString().trim()
            if (now != last) { last = now; onCommit(now) }
        }
        e.setOnEditorActionListener { _, action, _ -> if (action == EditorInfo.IME_ACTION_DONE) { doIt(); e.clearFocus(); true } else false }
        e.setOnFocusChangeListener { _, focus -> if (!focus) doIt() }
    }

    private fun textField(value: String, onCommit: (String) -> Unit): EditText = EditText(this).apply {
        setText(value); styleField(this); commitOnDone(this, value, onCommit)
    }

    private fun numField(value: Double, onCommit: (Double) -> Unit): EditText = EditText(this).apply {
        val s = fmt(value)
        setText(s); styleField(this)
        inputType = InputType.TYPE_CLASS_NUMBER or InputType.TYPE_NUMBER_FLAG_DECIMAL or InputType.TYPE_NUMBER_FLAG_SIGNED
        commitOnDone(this, s) { txt -> txt.toDoubleOrNull()?.let(onCommit) ?: run { message.text = "قيمة غير رقمية"; refreshAll() } }
    }

    private fun vecFields(arr: JSONArray, onCommit: (JSONArray) -> Unit): LinearLayout {
        val row = LinearLayout(this).apply { orientation = LinearLayout.HORIZONTAL; layoutDirection = View.LAYOUT_DIRECTION_LTR }
        val vals = DoubleArray(3) { arr.optDouble(it, 0.0) }
        for (i in 0 until 3) {
            val f = numField(vals[i]) { nv ->
                val out = JSONArray()
                for (j in 0 until 3) out.put(if (j == i) nv else vals[j])
                onCommit(out)
            }
            row.addView(f, LinearLayout.LayoutParams(0, -2, 1f).apply { setMargins(dp(2), 0, dp(2), 0) })
        }
        return row
    }

    // ------------------------------------------------------- Project / Console
    private fun buildProject(col: LinearLayout) {
        col.addView(btn(Strings.t("importProject"), true, true) { startImportPicker() })
        col.addView(btn(Strings.t("importPath")) { askText(Strings.t("importPath"), "/storage/emulated/0/") { analyzePath(it, null) } })
        col.addView(btn(Strings.t("scan")) {
            val r = HindNative.api("project.scan")
            message.text = if (r.optBoolean("ok")) r.optString("summary") else r.optString("error")
            refreshContent()
        })
        val assets = HindNative.api("assets.list", JSONObject().put("type", "Unknown")).optJSONArray("assets") ?: JSONArray()
        if (assets.length() == 0) col.addView(label(Strings.t("noAssets"), grey))
        for (i in 0 until assets.length()) {
            val a = assets.getJSONObject(i)
            col.addView(label("${a.optString("path")}  [${a.optString("type")}]", Color.WHITE, 13f))
        }
    }


    // ------------------------------------------------------------------ IMPORT PROJECT
    private val reqPick = 4001

    private fun startImportPicker() {
        val i = Intent(Intent.ACTION_OPEN_DOCUMENT).apply { addCategory(Intent.CATEGORY_OPENABLE); type = "*/*" }
        startActivityForResult(i, reqPick)
    }

    @Deprecated("Deprecated in Java")
    override fun onActivityResult(requestCode: Int, resultCode: Int, data: Intent?) {
        super.onActivityResult(requestCode, resultCode, data)
        if (requestCode != reqPick || resultCode != RESULT_OK) return
        val uri = data?.data ?: return
        copyThenAnalyze(uri)
    }

    private fun displayName(uri: Uri): String {
        var n = "import.bin"
        contentResolver.query(uri, null, null, null, null)?.use { c ->
            val idx = c.getColumnIndex(OpenableColumns.DISPLAY_NAME)
            if (idx >= 0 && c.moveToFirst()) n = c.getString(idx) ?: n
        }
        return n.replace(Regex("[^\\p{L}\\p{N}._ -]"), "_").take(80)
    }

    /** نافذة تقدّم غير قابلة للإغلاق: المحرك أحادي الخيط فنمنع أي لمس أثناء العمل الخلفي. */
    private fun busyDialog(text: String): AlertDialog =
        AlertDialog.Builder(this).setMessage(text).setCancelable(false).create().also { it.show() }

    private fun copyThenAnalyze(uri: Uri) {
        val dir = File(cacheDir, "imports").apply { deleteRecursively(); mkdirs() }
        val target = File(dir, displayName(uri))
        val busy = busyDialog(Strings.t("copying"))
        Thread {
            var err: String? = null
            try {
                contentResolver.openInputStream(uri)?.use { input -> target.outputStream().use { input.copyTo(it, 1 shl 16) } }
                    ?: run { err = Strings.t("cannotRead") }
            } catch (e: Exception) { err = e.message ?: Strings.t("cannotRead") }
            runOnUiThread {
                busy.dismiss()
                if (err != null) { target.delete(); showInfo(Strings.t("importProject"), err!!) }
                else analyzePath(target.absolutePath, target)
            }
        }.start()
    }

    private fun mb(b: Long) = String.format("%.1f MB", b / 1048576.0)

    private fun statusAr(s: String) = when (s) {
        "imported" -> "✔ ناجح"; "partial" -> "◐ جزئي"; "needsConversion" -> "⟳ يحتاج تحويلاً"
        "unsupported" -> "✖ غير مدعوم"; "failed" -> "✖ فشل"; else -> s
    }

    private fun analyzePath(path: String, temp: File?) {
        // فك .unitypackage وقراءة المجلدات الكبيرة قد يطولان: نعمل في خيط خلفي خلف نافذة تمنع اللمس
        val busy = busyDialog(Strings.t("analyzing"))
        Thread {
            val r = HindNative.api("import.analyze", JSONObject().put("path", path))
            runOnUiThread {
                busy.dismiss()
                if (!r.optBoolean("ok")) {
                    temp?.delete()
                    showInfo(Strings.t("importProject"), r.optString("error") + "\n\n" + Strings.t("pathHint"))
                } else showAnalysis(r.getJSONObject("analysis"), temp)
            }
        }.start()
    }

    private fun showAnalysis(a: JSONObject, temp: File?) {
        val id = a.optString("id")
        val sb = StringBuilder()
        sb.append(if (a.optBoolean("unityProject")) "مشروع Unity ${a.optString("unityVersion")}\n" else "المصدر: ${a.optString("kind")}\n")
        sb.append("الوجهة: Assets/Imported/${a.optString("name")}\n")
        val counts = a.optJSONObject("counts")
        counts?.keys()?.asSequence()?.sorted()?.forEach { sb.append("• $it: ${counts.optInt(it)}\n") }
        sb.append("المساحة المطلوبة: ${mb(a.optLong("bytesNeeded"))}\n")
        val w = a.optJSONArray("warnings") ?: JSONArray()
        for (i in 0 until w.length()) sb.append("\n⚠ ${w.getString(i)}")
        val tv = label(sb.toString(), Color.WHITE, 14f)
        val sv = ScrollView(this).apply { setPadding(dp(16), dp(8), dp(16), dp(8)); addView(tv) }
        AlertDialog.Builder(this).setTitle(Strings.t("analysis")).setView(sv).setCancelable(false)
            .setPositiveButton(Strings.t("importAll")) { _, _ -> runImport(id, null, temp) }
            .setNeutralButton(Strings.t("selectItems")) { _, _ -> selectItems(a, temp) }
            .setNegativeButton(Strings.t("cancel")) { _, _ -> HindNative.api("import.cancel", JSONObject().put("id", id)); temp?.delete() }
            .show()
    }

    private fun selectItems(a: JSONObject, temp: File?) {
        val id = a.optString("id")
        val items = a.optJSONArray("items") ?: JSONArray()
        val paths = ArrayList<String>(); val labels = ArrayList<CharSequence>()
        for (i in 0 until items.length()) {
            val it = items.getJSONObject(i)
            if (it.optString("status") == "unsupported") continue
            paths.add(it.optString("path")); labels.add(it.optString("path"))
        }
        if (paths.size > 300) {
            showInfo(Strings.t("selectItems"), "العناصر كثيرة (${paths.size}). اختيار العناصر متاح حتى 300 عنصر؛ استخدم «استيراد كل المدعوم».")
            showAnalysis(a, temp); return
        }
        val checked = BooleanArray(paths.size) { true }
        AlertDialog.Builder(this).setTitle(Strings.t("selectItems")).setCancelable(false)
            .setMultiChoiceItems(labels.toTypedArray(), checked) { _, which, on -> checked[which] = on }
            .setPositiveButton(Strings.t("importSelected")) { _, _ ->
                val sel = paths.filterIndexed { i, _ -> checked[i] }
                if (sel.isEmpty()) showAnalysis(a, temp) else runImport(id, sel, temp)
            }
            .setNegativeButton(Strings.t("cancel")) { _, _ -> showAnalysis(a, temp) }
            .show()
    }

    private fun runImport(id: String, selected: List<String>?, temp: File?) {
        val busy = busyDialog(Strings.t("importing"))
        val args = JSONObject().put("id", id)
        if (selected != null) args.put("selected", JSONArray(selected))
        Thread {
            val r = HindNative.api("import.run", args)
            runOnUiThread {
                busy.dismiss(); temp?.delete()
                refreshAll()
                if (!r.optBoolean("ok")) { showInfo(Strings.t("importProject"), r.optString("error")); return@runOnUiThread }
                showReport(r.getJSONObject("report"))
            }
        }.start()
    }

    private fun showReport(rep: JSONObject) {
        val sb = StringBuilder(rep.optString("summary")).append("\n\n")
        val items = rep.optJSONArray("items") ?: JSONArray()
        for (i in 0 until minOf(items.length(), 200)) {
            val it = items.getJSONObject(i)
            sb.append("${statusAr(it.optString("status"))}  ${it.optString("source")}")
            if (it.optString("note").isNotEmpty()) sb.append("\n    ${it.optString("note")}")
            sb.append("\n")
        }
        if (items.length() > 200) sb.append("… و${items.length() - 200} عنصراً آخر\n")
        val w = rep.optJSONArray("warnings") ?: JSONArray()
        for (i in 0 until minOf(w.length(), 50)) sb.append("\n⚠ ${w.getString(i)}")
        showInfo(Strings.t("report"), sb.toString())
    }

    private fun showInfo(title: String, text: String) {
        val sv = ScrollView(this).apply { setPadding(dp(16), dp(8), dp(16), dp(8)); addView(label(text, Color.WHITE, 13f)) }
        AlertDialog.Builder(this).setTitle(title).setView(sv).setPositiveButton(Strings.t("ok"), null).show()
    }

    private fun buildConsole(col: LinearLayout) {
        col.addView(btn(Strings.t("clear")) { HindNative.api("console.clear"); refreshContent() })
        val entries = HindNative.api("console").optJSONArray("entries") ?: JSONArray()
        for (i in entries.length() - 1 downTo 0) {
            val e = entries.getJSONObject(i)
            val color = when (e.optString("level")) { "error" -> Color.parseColor("#FF5555"); "warning" -> Color.parseColor("#FFC107"); else -> Color.LTGRAY }
            col.addView(label(e.optString("message"), color, 12f))
        }
    }
}
