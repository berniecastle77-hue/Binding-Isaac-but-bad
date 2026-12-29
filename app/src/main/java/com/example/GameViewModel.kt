package com.example

import android.app.Application
import androidx.lifecycle.AndroidViewModel
import com.example.game.GameEngine
import com.example.game.ScorePrefs
import com.example.game.SoundManager

class GameViewModel(application: Application) : AndroidViewModel(application) {
    private val prefs = ScorePrefs(application)
    private val sound = SoundManager(application, prefs.soundEnabled)
    val engine = GameEngine(sound, prefs)

    fun onAppPaused() {
        engine.pauseIfPlaying()
    }
}
