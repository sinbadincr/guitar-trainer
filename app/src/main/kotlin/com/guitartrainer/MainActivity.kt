package com.guitartrainer

import android.Manifest
import android.content.pm.PackageManager
import android.os.Bundle
import android.util.Log
import androidx.activity.ComponentActivity
import androidx.activity.compose.setContent
import androidx.activity.result.contract.ActivityResultContracts
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.material3.Text
import androidx.compose.runtime.LaunchedEffect
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.setValue
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.core.content.ContextCompat
import androidx.compose.runtime.withFrameNanos
import androidx.lifecycle.DefaultLifecycleObserver
import androidx.lifecycle.LifecycleOwner
import com.guitartrainer.nativebridge.NativeTuner

private const val TAG = "GtTuner"
private val NOTE_NAMES = arrayOf("C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B")

// Placeholder for the engine checkpoint (T028). T037 replaces it with the real tuner screen:
// it shows the latest reading as text and logs every change so the engine can be checked
// from `adb logcat -s GtTuner`.
class MainActivity : ComponentActivity() {

    private val tuner = NativeTuner()
    private var line by mutableStateOf("")

    private val permission =
        registerForActivityResult(ActivityResultContracts.RequestPermission()) { granted ->
            if (granted) startEngine() else line = "Microphone permission denied"
        }

    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        tuner.create()
        lifecycle.addObserver(object : DefaultLifecycleObserver {
            override fun onStart(owner: LifecycleOwner) {
                if (hasMicPermission()) startEngine() else permission.launch(Manifest.permission.RECORD_AUDIO)
            }

            override fun onStop(owner: LifecycleOwner) {
                tuner.stop()
            }
        })

        val version = nativeVersion()
        setContent {
            LaunchedEffect(Unit) {
                while (true) {
                    withFrameNanos { }
                    if (tuner.readLatest()) report()
                }
            }
            Column(
                Modifier.fillMaxSize(),
                verticalArrangement = Arrangement.Center,
                horizontalAlignment = Alignment.CenterHorizontally,
            ) {
                Text(version)
                Text(line)
            }
        }
    }

    override fun onDestroy() {
        tuner.destroy()
        super.onDestroy()
    }

    private fun hasMicPermission() =
        ContextCompat.checkSelfPermission(this, Manifest.permission.RECORD_AUDIO) ==
            PackageManager.PERMISSION_GRANTED

    private fun startEngine() {
        val code = tuner.start()
        tuner.refreshStatus()
        val s = tuner.statusInts
        Log.i(TAG, "start=$code state=${s[0]} path=${s[1]} rate=${s[3]} burst=${s[4]} lastOpenError=${s[6]}")
        line = if (code == NativeTuner.START_OK) "Listening" else "Cannot open microphone ($code)"
    }

    private fun report() {
        val l = tuner.readingLongs
        val f = tuner.readingFloats
        line = if (l[1] == 1L) {
            val midi = l[2].toInt()
            val note = NOTE_NAMES[midi % 12] + (midi / 12 - 1)
            "%s %+.1f cents  %.1f Hz".format(note, f[1], f[0])
        } else {
            "Resting"
        }
        Log.i(TAG, "seq=${l[0]} onset=${l[3]} $line clarity=${"%.3f".format(f[2])}")
    }

    private external fun nativeVersion(): String

    companion object {
        init {
            System.loadLibrary("gtnative")
        }
    }
}
