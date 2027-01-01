package com.winlator.core;

import android.content.Context;

import java.io.BufferedInputStream;
import java.io.File;
import java.io.FileInputStream;
import java.io.IOException;
import java.io.InputStream;

/** Nexus: las piezas grandes no vienen en la APK; se bajan a files/windows y se leen de ahí. */
public abstract class Activos {
    public static File carpeta(Context context) {
        return new File(context.getFilesDir(), "windows");
    }

    public static InputStream open(Context context, String ruta) throws IOException {
        File f = new File(carpeta(context), ruta);
        return f.isFile() ? new BufferedInputStream(new FileInputStream(f)) : context.getAssets().open(ruta);
    }
}
