package com.example.game

import android.content.Context
import android.content.Intent
import android.net.Uri
import androidx.core.content.FileProvider
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.withContext
import java.io.File
import java.io.OutputStream
import java.util.zip.ZipEntry
import java.util.zip.ZipOutputStream

object PspExporter {

    const val EXPORT_FILENAME = "CriptaDeLagrimas_PSP_PSPSDK.zip"

    private val entries = listOf(
        "psp/main.c" to "main.c",
        "psp/font5x7.h" to "font5x7.h",
        "psp/psp_audio.h" to "psp_audio.h",
        "psp/menu_art.h" to "menu_art.h",
        "psp/dungeon_art.h" to "dungeon_art.h",
        "psp/Makefile" to "Makefile",
        "psp/ICON0.PNG" to "ICON0.PNG",
        "psp/PIC1.PNG" to "PIC1.PNG",
        "psp/README_PPSSPP.txt" to "README_PPSSPP.txt",
        "psp/build-psp.yml" to ".github/workflows/build-psp.yml",
    )

    suspend fun writeZipToUri(context: Context, uri: Uri): Result<Unit> = withContext(Dispatchers.IO) {
        runCatching {
            val out = context.contentResolver.openOutputStream(uri)
                ?: error("No se pudo abrir el destino para guardar el archivo.")
            out.use { stream ->
                writeZip(context, stream)
            }
        }
    }

    suspend fun createShareIntent(context: Context): Result<Intent> = withContext(Dispatchers.IO) {
        runCatching {
            val exportDir = File(context.cacheDir, "psp_export").apply { mkdirs() }
            val zipFile = File(exportDir, EXPORT_FILENAME)
            zipFile.outputStream().use { stream ->
                writeZip(context, stream)
            }
            val contentUri = FileProvider.getUriForFile(
                context,
                "${context.packageName}.fileprovider",
                zipFile,
            )
            Intent(Intent.ACTION_SEND).apply {
                type = "application/zip"
                putExtra(Intent.EXTRA_STREAM, contentUri)
                putExtra(Intent.EXTRA_SUBJECT, "Cripta de Lágrimas - Proyecto PSP (PSPSDK)")
                putExtra(
                    Intent.EXTRA_TEXT,
                    "Proyecto fuente PSP/PPSSPP listo para compilar EBOOT.PBP con PSPSDK, Docker o GitHub Actions."
                )
                addFlags(Intent.FLAG_GRANT_READ_URI_PERMISSION)
            }
        }
    }

    private fun writeZip(context: Context, out: OutputStream) {
        ZipOutputStream(out).use { zos ->
            for ((assetPath, zipName) in entries) {
                val entry = ZipEntry(zipName)
                zos.putNextEntry(entry)
                context.assets.open(assetPath).use { input ->
                    input.copyTo(zos)
                }
                zos.closeEntry()
            }
        }
    }
}
