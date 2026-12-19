package com.hindgame.engine

import org.json.JSONObject

/** الجسر إلى نواة C++. كل شيء عبر call(أمر، معاملات JSON) ويعيد JSON فيه ok وربما error. */
object HindNative {
    init {
        System.loadLibrary("c++_shared")
        System.loadLibrary("hindjni")
    }

    external fun version(): String
    private external fun call(cmd: String, args: String): String
    external fun renderLines(w: Float, h: Float): FloatArray

    /** يستدعي أمراً. لا يرمي استثناءً: عند أي خلل يعيد ok=false. */
    fun api(cmd: String, args: JSONObject = JSONObject()): JSONObject =
        try { JSONObject(call(cmd, args.toString())) }
        catch (e: Exception) { JSONObject().put("ok", false).put("error", e.message ?: "خطأ غير معروف") }
}
