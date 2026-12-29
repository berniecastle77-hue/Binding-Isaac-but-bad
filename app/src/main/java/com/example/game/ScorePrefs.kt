package com.example.game

import android.content.Context
import android.content.SharedPreferences

class ScorePrefs(context: Context) {
    private val prefs: SharedPreferences =
        context.getSharedPreferences("cripta_lagrimas_prefs", Context.MODE_PRIVATE)

    var bestFloor: Int
        get() = prefs.getInt(KEY_BEST_FLOOR, 1)
        set(value) {
            if (value > bestFloor) {
                prefs.edit().putInt(KEY_BEST_FLOOR, value).apply()
            }
        }

    var bestScore: Int
        get() = prefs.getInt(KEY_BEST_SCORE, 0)
        set(value) {
            if (value > bestScore) {
                prefs.edit().putInt(KEY_BEST_SCORE, value).apply()
            }
        }

    var soundEnabled: Boolean
        get() = prefs.getBoolean(KEY_SOUND, true)
        set(value) {
            prefs.edit().putBoolean(KEY_SOUND, value).apply()
        }

    private companion object {
        const val KEY_BEST_FLOOR = "best_floor"
        const val KEY_BEST_SCORE = "best_score"
        const val KEY_SOUND = "sound_enabled"
    }
}
