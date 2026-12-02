package com.guitartrainer

import android.os.Bundle
import androidx.activity.ComponentActivity
import androidx.activity.compose.setContent
import androidx.activity.enableEdgeToEdge
import androidx.activity.viewModels
import androidx.compose.runtime.LaunchedEffect
import androidx.lifecycle.DefaultLifecycleObserver
import androidx.lifecycle.Lifecycle
import androidx.lifecycle.LifecycleOwner
import androidx.lifecycle.compose.LocalLifecycleOwner
import androidx.lifecycle.repeatOnLifecycle
import com.guitartrainer.permission.MicPermission
import com.guitartrainer.tuner.TunerScreen
import com.guitartrainer.tuner.TunerViewModel
import com.guitartrainer.ui.GuitarTrainerTheme

class MainActivity : ComponentActivity() {

    private val viewModel: TunerViewModel by viewModels()
    private lateinit var micPermission: MicPermission

    override fun onCreate(savedInstanceState: Bundle?) {
        enableEdgeToEdge()
        super.onCreate(savedInstanceState)

        // Registers the permission launcher, so it has to exist before the activity starts.
        micPermission = MicPermission(this) { viewModel.onAccessChanged(it) }

        // The microphone is open only while the app is in the foreground (FR-010).
        lifecycle.addObserver(object : DefaultLifecycleObserver {
            override fun onStart(owner: LifecycleOwner) {
                micPermission.refresh()
                viewModel.onStart(micPermission.access)
            }

            override fun onStop(owner: LifecycleOwner) {
                viewModel.onStop()
            }
        })

        setContent {
            GuitarTrainerTheme {
                val lifecycleOwner = LocalLifecycleOwner.current
                LaunchedEffect(lifecycleOwner) {
                    lifecycleOwner.repeatOnLifecycle(Lifecycle.State.STARTED) {
                        viewModel.pollFrames()
                    }
                }
                TunerScreen(
                    state = viewModel.state,
                    onRequestPermission = micPermission::request,
                    onOpenSettings = micPermission::openSettings,
                    onRetry = viewModel::retry,
                )
            }
        }
    }
}
