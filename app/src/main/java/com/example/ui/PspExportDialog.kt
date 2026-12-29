package com.example.ui

import android.content.Intent
import androidx.activity.compose.rememberLauncherForActivityResult
import androidx.activity.result.contract.ActivityResultContracts
import androidx.compose.foundation.BorderStroke
import androidx.compose.foundation.background
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.Spacer
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.height
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.size
import androidx.compose.foundation.rememberScrollState
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.foundation.verticalScroll
import androidx.compose.material.icons.Icons
import androidx.compose.material.icons.filled.CheckCircle
import androidx.compose.material.icons.filled.Download
import androidx.compose.material.icons.filled.Gamepad
import androidx.compose.material.icons.filled.Share
import androidx.compose.material3.Button
import androidx.compose.material3.ButtonDefaults
import androidx.compose.material3.Icon
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.OutlinedButton
import androidx.compose.material3.Surface
import androidx.compose.material3.Text
import androidx.compose.material3.TextButton
import androidx.compose.runtime.Composable
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.rememberCoroutineScope
import androidx.compose.runtime.setValue
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.platform.LocalContext
import androidx.compose.ui.platform.testTag
import androidx.compose.ui.res.stringResource
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp
import androidx.compose.ui.window.Dialog
import com.example.R
import com.example.game.PspExporter
import com.example.ui.theme.CandleGold
import com.example.ui.theme.CryptBorder
import com.example.ui.theme.CryptSurface
import com.example.ui.theme.CryptSurfaceElevated
import com.example.ui.theme.CryptVoid
import com.example.ui.theme.ParchmentBone
import com.example.ui.theme.ParchmentMuted
import com.example.ui.theme.ShopEmerald
import com.example.ui.theme.TearCyan
import kotlinx.coroutines.launch

@Composable
fun PspExportDialog(onDismiss: () -> Unit) {
    val context = LocalContext.current
    val scope = rememberCoroutineScope()
    var statusMessage by remember { mutableStateOf<String?>(null) }
    var isError by remember { mutableStateOf(false) }
    var busy by remember { mutableStateOf(false) }

    val saveSuccessMsg = stringResource(R.string.psp_export_saved)
    val saveErrorMsg = stringResource(R.string.psp_export_error)

    val createDocLauncher = rememberLauncherForActivityResult(
        contract = ActivityResultContracts.CreateDocument("application/zip")
    ) { uri ->
        if (uri == null) return@rememberLauncherForActivityResult
        busy = true
        scope.launch {
            val res = PspExporter.writeZipToUri(context, uri)
            busy = false
            if (res.isSuccess) {
                isError = false
                statusMessage = saveSuccessMsg
            } else {
                isError = true
                statusMessage = saveErrorMsg
            }
        }
    }

    Dialog(onDismissRequest = onDismiss) {
        Surface(
            color = CryptSurfaceElevated,
            shape = RoundedCornerShape(20.dp),
            border = BorderStroke(1.5.dp, CandleGold.copy(alpha = 0.65f)),
        ) {
            Column(
                modifier = Modifier
                    .padding(20.dp)
                    .verticalScroll(rememberScrollState()),
                verticalArrangement = Arrangement.spacedBy(10.dp),
            ) {
                Row(
                    verticalAlignment = Alignment.CenterVertically,
                    horizontalArrangement = Arrangement.spacedBy(10.dp),
                ) {
                    Icon(
                        imageVector = Icons.Filled.Gamepad,
                        contentDescription = null,
                        tint = CandleGold,
                        modifier = Modifier.size(26.dp),
                    )
                    Text(
                        text = stringResource(R.string.psp_dialog_title),
                        style = MaterialTheme.typography.headlineMedium,
                        color = CandleGold,
                    )
                }

                Text(
                    text = stringResource(R.string.psp_dialog_honest_note),
                    style = MaterialTheme.typography.bodyMedium,
                    color = ParchmentBone,
                )

                Surface(
                    color = CryptSurface,
                    shape = RoundedCornerShape(12.dp),
                    border = BorderStroke(1.dp, CryptBorder),
                ) {
                    Column(
                        modifier = Modifier.padding(12.dp),
                        verticalArrangement = Arrangement.spacedBy(6.dp),
                    ) {
                        Text(
                            text = stringResource(R.string.psp_includes_title),
                            style = MaterialTheme.typography.labelSmall,
                            color = TearCyan,
                        )
                        Text("• main.c, font5x7.h y psp_audio.h (Edición v5.0)", style = MaterialTheme.typography.bodyMedium, color = ParchmentMuted)
                        Text("• menu_art.h y dungeon_art.h (Menú y texturas PSP)", style = MaterialTheme.typography.bodyMedium, color = ParchmentMuted)
                        Text("• Makefile — Compilación oficial PSPSDK + audio", style = MaterialTheme.typography.bodyMedium, color = ParchmentMuted)
                        Text("• ICON0.PNG (144×80) y PIC1.PNG (480×272)", style = MaterialTheme.typography.bodyMedium, color = ParchmentMuted)
                        Text("• build-psp.yml — GitHub Actions automático", style = MaterialTheme.typography.bodyMedium, color = ParchmentMuted)
                    }
                }

                Column(verticalArrangement = Arrangement.spacedBy(4.dp)) {
                    Text(
                        text = stringResource(R.string.psp_steps_title),
                        style = MaterialTheme.typography.labelSmall,
                        color = CandleGold,
                    )
                    Text(
                        text = stringResource(R.string.psp_step_1),
                        style = MaterialTheme.typography.bodyMedium,
                        color = ParchmentBone,
                    )
                    Text(
                        text = stringResource(R.string.psp_step_2),
                        style = MaterialTheme.typography.bodyMedium,
                        color = ParchmentBone,
                    )
                    Text(
                        text = stringResource(R.string.psp_step_3),
                        style = MaterialTheme.typography.bodyMedium,
                        color = ParchmentBone,
                    )
                }

                if (statusMessage != null) {
                    Box(
                        modifier = Modifier
                            .fillMaxWidth()
                            .background(
                                color = (if (isError) Color(0xFFD93848) else ShopEmerald).copy(alpha = 0.16f),
                                shape = RoundedCornerShape(10.dp),
                            )
                            .padding(horizontal = 12.dp, vertical = 8.dp),
                    ) {
                        Row(
                            verticalAlignment = Alignment.CenterVertically,
                            horizontalArrangement = Arrangement.spacedBy(8.dp),
                        ) {
                            Icon(
                                imageVector = Icons.Filled.CheckCircle,
                                contentDescription = null,
                                tint = if (isError) Color(0xFFD93848) else ShopEmerald,
                                modifier = Modifier.size(18.dp),
                            )
                            Text(
                                text = statusMessage.orEmpty(),
                                style = MaterialTheme.typography.bodyMedium,
                                color = ParchmentBone,
                            )
                        }
                    }
                }

                Spacer(Modifier.height(2.dp))

                Button(
                    onClick = { createDocLauncher.launch(PspExporter.EXPORT_FILENAME) },
                    enabled = !busy,
                    shape = RoundedCornerShape(12.dp),
                    colors = ButtonDefaults.buttonColors(containerColor = CandleGold, contentColor = CryptVoid),
                    modifier = Modifier
                        .testTag("psp_save_zip_button")
                        .fillMaxWidth()
                        .height(48.dp),
                ) {
                    Icon(Icons.Filled.Download, null, modifier = Modifier.size(20.dp))
                    Spacer(Modifier.size(8.dp))
                    Text(
                        text = stringResource(R.string.psp_save_zip),
                        style = MaterialTheme.typography.labelLarge.copy(fontSize = 14.sp),
                    )
                }

                OutlinedButton(
                    onClick = {
                        busy = true
                        scope.launch {
                            val res = PspExporter.createShareIntent(context)
                            busy = false
                            res.onSuccess { intent ->
                                context.startActivity(Intent.createChooser(intent, "Compartir proyecto PSP"))
                            }.onFailure {
                                isError = true
                                statusMessage = saveErrorMsg
                            }
                        }
                    },
                    enabled = !busy,
                    shape = RoundedCornerShape(12.dp),
                    border = BorderStroke(1.dp, TearCyan.copy(alpha = 0.7f)),
                    modifier = Modifier
                        .testTag("psp_share_zip_button")
                        .fillMaxWidth()
                        .height(48.dp),
                ) {
                    Icon(Icons.Filled.Share, null, tint = TearCyan, modifier = Modifier.size(18.dp))
                    Spacer(Modifier.size(8.dp))
                    Text(
                        text = stringResource(R.string.psp_share_zip),
                        style = MaterialTheme.typography.labelLarge.copy(fontSize = 13.sp),
                        color = TearCyan,
                    )
                }

                TextButton(
                    onClick = onDismiss,
                    modifier = Modifier
                        .align(Alignment.End)
                        .testTag("psp_close_button"),
                ) {
                    Text(stringResource(R.string.menu_close), color = ParchmentMuted)
                }
            }
        }
    }
}
