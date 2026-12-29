package com.example.game

import android.content.Context
import android.media.AudioAttributes
import android.media.AudioFormat
import android.media.AudioTrack
import android.os.Build
import android.os.VibrationEffect
import android.os.Vibrator
import android.os.VibratorManager
import kotlinx.coroutines.CoroutineScope
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.SupervisorJob
import kotlinx.coroutines.launch
import kotlin.math.PI
import kotlin.math.exp
import kotlin.math.sin
import kotlin.random.Random

/**
 * Zero-asset procedural PCM sound synthesizer + subtle haptic engine.
 * Gives every tear shot, hit, door slam, coin chime, and bomb blast tactile crunch.
 */
class SoundManager(context: Context, initialEnabled: Boolean) {

    @Volatile
    var enabled: Boolean = initialEnabled

    private val scope = CoroutineScope(SupervisorJob() + Dispatchers.Default)
    private val sampleRate = 22050
    private val vibrator: Vibrator? = if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.S) {
        context.getSystemService(VibratorManager::class.java)?.defaultVibrator
    } else {
        @Suppress("DEPRECATION")
        context.getSystemService(Context.VIBRATOR_SERVICE) as? Vibrator
    }

    private fun playPcm(samples: ShortArray) {
        if (!enabled) return
        scope.launch {
            runCatching {
                val track = AudioTrack.Builder()
                    .setAudioAttributes(
                        AudioAttributes.Builder()
                            .setUsage(AudioAttributes.USAGE_GAME)
                            .setContentType(AudioAttributes.CONTENT_TYPE_SONIFICATION)
                            .build()
                    )
                    .setAudioFormat(
                        AudioFormat.Builder()
                            .setEncoding(AudioFormat.ENCODING_PCM_16BIT)
                            .setSampleRate(sampleRate)
                            .setChannelMask(AudioFormat.CHANNEL_OUT_MONO)
                            .build()
                    )
                    .setBufferSizeInBytes(samples.size * 2)
                    .setTransferMode(AudioTrack.MODE_STATIC)
                    .build()
                track.write(samples, 0, samples.size)
                track.play()
                val durationMs = (samples.size * 1000L) / sampleRate + 60L
                kotlinx.coroutines.delay(durationMs)
                track.stop()
                track.release()
            }
        }
    }

    private fun synthSweep(
        startHz: Float,
        endHz: Float,
        durationSec: Float,
        volume: Float = 0.28f,
        noiseMix: Float = 0f,
    ): ShortArray {
        val count = (sampleRate * durationSec).toInt().coerceAtLeast(1)
        val out = ShortArray(count)
        var phase = 0.0
        for (i in 0 until count) {
            val t = i.toFloat() / count
            val freq = startHz + (endHz - startHz) * t
            phase += (2.0 * PI * freq) / sampleRate
            val env = exp(-t * 4.2f)
            val tone = sin(phase).toFloat() * (1f - noiseMix)
            val noise = (Random.nextFloat() * 2f - 1f) * noiseMix
            val sample = ((tone + noise) * env * volume).coerceIn(-1f, 1f)
            out[i] = (sample * Short.MAX_VALUE).toInt().toShort()
        }
        return out
    }

    private fun synthArpeggio(notes: FloatArray, noteDurSec: Float, volume: Float = 0.24f): ShortArray {
        val perNote = (sampleRate * noteDurSec).toInt()
        val out = ShortArray(perNote * notes.size)
        var phase = 0.0
        for (nIdx in notes.indices) {
            val freq = notes[nIdx]
            for (i in 0 until perNote) {
                val t = i.toFloat() / perNote
                phase += (2.0 * PI * freq) / sampleRate
                val env = (1f - t * 0.7f) * (if (t < 0.06f) t / 0.06f else 1f)
                val v = (sin(phase).toFloat() * env * volume).coerceIn(-1f, 1f)
                out[nIdx * perNote + i] = (v * Short.MAX_VALUE).toInt().toShort()
            }
        }
        return out
    }

    fun tearShot() {
        val pitchJitter = Random.nextFloat() * 55f
        playPcm(synthSweep(460f + pitchJitter, 190f, 0.075f, volume = 0.16f, noiseMix = 0.12f))
    }

    fun tearSplat() {
        playPcm(synthSweep(220f, 95f, 0.055f, volume = 0.11f, noiseMix = 0.35f))
    }

    fun enemyHurt() {
        playPcm(synthSweep(280f, 130f, 0.065f, volume = 0.2f, noiseMix = 0.25f))
    }

    fun enemyDie() {
        playPcm(synthSweep(240f, 68f, 0.18f, volume = 0.26f, noiseMix = 0.4f))
        vibrate(18)
    }

    fun playerHurt() {
        playPcm(synthSweep(190f, 62f, 0.26f, volume = 0.36f, noiseMix = 0.35f))
        vibrate(65)
    }

    fun pickupCoin() {
        playPcm(synthArpeggio(floatArrayOf(988f, 1318f), 0.06f, volume = 0.2f))
        vibrate(10)
    }

    fun pickupHeart() {
        playPcm(synthArpeggio(floatArrayOf(523f, 659f, 784f), 0.065f, volume = 0.22f))
        vibrate(14)
    }

    fun pickupItem() {
        playPcm(synthArpeggio(floatArrayOf(659f, 880f, 1046f), 0.07f, volume = 0.22f))
        vibrate(18)
    }

    fun relicFanfare() {
        playPcm(synthArpeggio(floatArrayOf(392f, 523f, 659f, 784f, 1046f), 0.095f, volume = 0.28f))
        vibrate(45)
    }

    fun doorOpen() {
        playPcm(synthSweep(140f, 260f, 0.16f, volume = 0.22f, noiseMix = 0.18f))
    }

    fun bombPlace() {
        playPcm(synthSweep(160f, 90f, 0.1f, volume = 0.24f, noiseMix = 0.1f))
        vibrate(20)
    }

    fun bombExplode() {
        playPcm(synthSweep(130f, 34f, 0.42f, volume = 0.45f, noiseMix = 0.65f))
        vibrate(110)
    }

    fun bossRoar() {
        playPcm(synthSweep(150f, 48f, 0.48f, volume = 0.36f, noiseMix = 0.38f))
        vibrate(90)
    }

    fun descend() {
        playPcm(synthArpeggio(floatArrayOf(392f, 311f, 261f, 196f), 0.11f, volume = 0.26f))
        vibrate(35)
    }

    fun uiTap() {
        playPcm(synthSweep(520f, 380f, 0.04f, volume = 0.12f))
    }

    private fun vibrate(ms: Long) {
        if (!enabled) return
        val vib = vibrator ?: return
        if (!vib.hasVibrator()) return
        runCatching {
            if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.O) {
                vib.vibrate(VibrationEffect.createOneShot(ms, VibrationEffect.DEFAULT_AMPLITUDE))
            } else {
                @Suppress("DEPRECATION")
                vib.vibrate(ms)
            }
        }
    }
}
