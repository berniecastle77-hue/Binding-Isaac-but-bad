package com.example

import android.os.Bundle
import androidx.activity.ComponentActivity
import androidx.activity.SystemBarStyle
import androidx.activity.compose.setContent
import androidx.activity.enableEdgeToEdge
import androidx.activity.viewModels
import androidx.compose.ui.graphics.toArgb
import com.example.ui.CriptaAppRoot
import com.example.ui.theme.CryptVoid
import com.example.ui.theme.CriptaDeLagrimasTheme

class MainActivity : ComponentActivity() {

    private val viewModel: GameViewModel by viewModels()

    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        enableEdgeToEdge(
            statusBarStyle = SystemBarStyle.dark(CryptVoid.toArgb()),
            navigationBarStyle = SystemBarStyle.dark(CryptVoid.toArgb()),
        )
        setContent {
            CriptaDeLagrimasTheme {
                CriptaAppRoot(engine = viewModel.engine)
            }
        }
    }

    override fun onPause() {
        super.onPause()
        viewModel.onAppPaused()
    }
}
