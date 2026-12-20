package com.b13.mapforge;

import android.app.Activity;
import android.app.AlertDialog;
import android.content.ContentValues;
import android.content.Intent;
import android.graphics.Bitmap;
import android.graphics.BitmapFactory;
import android.net.Uri;
import android.opengl.GLSurfaceView;
import android.os.Build;
import android.os.Bundle;
import android.os.Environment;
import android.provider.MediaStore;
import android.provider.OpenableColumns;
import android.database.Cursor;
import android.view.MotionEvent;
import android.view.View;
import android.view.WindowManager;
import android.widget.EditText;
import android.widget.Toast;

import java.io.ByteArrayOutputStream;
import java.io.File;
import java.io.FileInputStream;
import java.io.InputStream;
import java.io.OutputStream;
import java.nio.ByteBuffer;
import java.nio.charset.StandardCharsets;

import javax.microedition.khronos.egl.EGLConfig;
import javax.microedition.khronos.opengles.GL10;

/**
 * Casca Android mínima do MAPFORGE.
 * Só janela OpenGL, toque, seletor de arquivos e diálogos —
 * a engine e o editor são 100% C++ nativo (libmapforge.so).
 */
public class MainActivity extends Activity implements GLSurfaceView.Renderer {
    static { System.loadLibrary("mapforge"); }

    private GLSurfaceView glView;
    private long ultimoFrameNs = 0;
    private String tipoSeletor = "";
    private static final int REQ_ARQUIVO = 1001;

    private native void nativeInit(String pastaArquivos);
    private native void nativeResize(int w, int h);
    private native void nativeDraw(float dt);
    private native void nativeTouch(int acao, int id, float x, float y);
    private native void nativeIcone(String nome, int w, int h, byte[] rgba);
    private native void nativeImportAsset(String nome, byte[] dados);
    private native void nativeImportTexture(String nome, int w, int h, byte[] rgba);
    private native void nativeImportMap(String conteudo);
    private native void nativeTextResult(int id, String texto);

    @Override
    protected void onCreate(Bundle savedInstanceState) {
        super.onCreate(savedInstanceState);
        getWindow().addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);
        esconderBarras();
        glView = new GLSurfaceView(this);
        glView.setEGLContextClientVersion(3);
        glView.setRenderer(this);
        glView.setRenderMode(GLSurfaceView.RENDERMODE_CONTINUOUSLY);
        glView.setOnTouchListener((v, ev) -> {
            int acao = ev.getActionMasked();
            int idx = ev.getActionIndex();
            switch (acao) {
                case MotionEvent.ACTION_DOWN:
                case MotionEvent.ACTION_POINTER_DOWN:
                    nativeTouch(0, ev.getPointerId(idx), ev.getX(idx), ev.getY(idx));
                    break;
                case MotionEvent.ACTION_MOVE:
                    for (int i = 0; i < ev.getPointerCount(); i++)
                        nativeTouch(1, ev.getPointerId(i), ev.getX(i), ev.getY(i));
                    break;
                case MotionEvent.ACTION_UP:
                case MotionEvent.ACTION_POINTER_UP:
                    nativeTouch(2, ev.getPointerId(idx), ev.getX(idx), ev.getY(idx));
                    break;
                case MotionEvent.ACTION_CANCEL:
                    nativeTouch(3, ev.getPointerId(idx), ev.getX(idx), ev.getY(idx));
                    break;
            }
            return true;
        });
        setContentView(glView);
    }

    private void esconderBarras() {
        View decor = getWindow().getDecorView();
        decor.setSystemUiVisibility(
                View.SYSTEM_UI_FLAG_IMMERSIVE_STICKY
                        | View.SYSTEM_UI_FLAG_FULLSCREEN
                        | View.SYSTEM_UI_FLAG_HIDE_NAVIGATION
                        | View.SYSTEM_UI_FLAG_LAYOUT_FULLSCREEN
                        | View.SYSTEM_UI_FLAG_LAYOUT_HIDE_NAVIGATION
                        | View.SYSTEM_UI_FLAG_LAYOUT_STABLE);
    }

    @Override
    public void onWindowFocusChanged(boolean hasFocus) {
        super.onWindowFocusChanged(hasFocus);
        if (hasFocus) esconderBarras();
    }

    @Override protected void onPause() { super.onPause(); glView.onPause(); }
    @Override protected void onResume() { super.onResume(); glView.onResume(); esconderBarras(); }

    // ---------- GLSurfaceView.Renderer (thread GL) ----------
    @Override
    public void onSurfaceCreated(GL10 gl, EGLConfig config) {
        nativeInit(getFilesDir().getAbsolutePath());
        carregarIcones();
        ultimoFrameNs = System.nanoTime();
    }

    @Override
    public void onSurfaceChanged(GL10 gl, int w, int h) {
        nativeResize(w, h);
    }

    @Override
    public void onDrawFrame(GL10 gl) {
        long agora = System.nanoTime();
        float dt = (agora - ultimoFrameNs) / 1_000_000_000.0f;
        ultimoFrameNs = agora;
        if (dt > 0.1f) dt = 0.1f;
        nativeDraw(dt);
    }

    /** Ícones PNG open-source em assets/icons/ (ver LICENSE na pasta). */
    private void carregarIcones() {
        try {
            String[] arquivos = getAssets().list("icons");
            if (arquivos == null) return;
            for (String nome : arquivos) {
                if (!nome.toLowerCase().endsWith(".png")) continue;
                try (InputStream in = getAssets().open("icons/" + nome)) {
                    Bitmap bmp = BitmapFactory.decodeStream(in);
                    if (bmp == null) continue;
                    if (bmp.getConfig() != Bitmap.Config.ARGB_8888)
                        bmp = bmp.copy(Bitmap.Config.ARGB_8888, false);
                    ByteBuffer buf = ByteBuffer.allocate(bmp.getByteCount());
                    bmp.copyPixelsToBuffer(buf);
                    String chave = nome.substring(0, nome.length() - 4);
                    nativeIcone(chave, bmp.getWidth(), bmp.getHeight(), buf.array());
                } catch (Exception ignored) { }
            }
        } catch (Exception ignored) { }
    }

    // ---------- chamadas vindas do C++ ----------
    public void abrirSeletor(String tipo) {
        tipoSeletor = tipo;
        runOnUiThread(() -> {
            Intent intent = new Intent(Intent.ACTION_OPEN_DOCUMENT);
            intent.addCategory(Intent.CATEGORY_OPENABLE);
            intent.setType("textura".equals(tipo) ? "image/*" : "*/*");
            try {
                startActivityForResult(intent, REQ_ARQUIVO);
            } catch (Exception e) {
                Toast.makeText(this, "Nenhum seletor de arquivos encontrado", Toast.LENGTH_SHORT).show();
            }
        });
    }

    public void salvarNosDownloads(String caminho) {
        runOnUiThread(() -> {
            try {
                File arquivo = new File(caminho);
                byte[] dados = lerArquivo(arquivo);
                String nome = arquivo.getName();
                String mime = nome.endsWith(".png") ? "image/png"
                        : nome.endsWith(".json") ? "application/json"
                        : nome.endsWith(".glb") ? "model/gltf-binary" : "text/plain";
                if (Build.VERSION.SDK_INT >= 29) {
                    ContentValues valores = new ContentValues();
                    valores.put(MediaStore.Downloads.DISPLAY_NAME, nome);
                    valores.put(MediaStore.Downloads.MIME_TYPE, mime);
                    valores.put(MediaStore.Downloads.RELATIVE_PATH, Environment.DIRECTORY_DOWNLOADS);
                    Uri uri = getContentResolver().insert(MediaStore.Downloads.EXTERNAL_CONTENT_URI, valores);
                    if (uri != null) {
                        try (OutputStream out = getContentResolver().openOutputStream(uri)) {
                            if (out != null) out.write(dados);
                        }
                    }
                } else {
                    File destino = new File(
                            Environment.getExternalStoragePublicDirectory(Environment.DIRECTORY_DOWNLOADS), nome);
                    try (java.io.FileOutputStream out = new java.io.FileOutputStream(destino)) {
                        out.write(dados);
                    }
                }
            } catch (Exception e) {
                Toast.makeText(this, "Erro ao salvar nos Downloads", Toast.LENGTH_SHORT).show();
            }
        });
    }

    public void pedirTexto(int id, String titulo, String inicial) {
        runOnUiThread(() -> {
            EditText campo = new EditText(this);
            campo.setText(inicial);
            campo.setSelection(campo.getText().length());
            new AlertDialog.Builder(this)
                    .setTitle(titulo)
                    .setView(campo)
                    .setPositiveButton("OK", (d, w) ->
                            glView.queueEvent(() -> nativeTextResult(id, campo.getText().toString())))
                    .setNegativeButton("Cancelar", null)
                    .show();
        });
    }

    public void mostrarToast(String msg) {
        runOnUiThread(() -> Toast.makeText(this, msg, Toast.LENGTH_SHORT).show());
    }

    // ---------- resultado do seletor de arquivos ----------
    @Override
    protected void onActivityResult(int requestCode, int resultCode, Intent data) {
        super.onActivityResult(requestCode, resultCode, data);
        if (requestCode != REQ_ARQUIVO || resultCode != RESULT_OK || data == null) return;
        Uri uri = data.getData();
        if (uri == null) return;
        String nome = nomeDoArquivo(uri);
        new Thread(() -> {
            try {
                if ("textura".equals(tipoSeletor)) {
                    Bitmap bmp;
                    try (InputStream in = getContentResolver().openInputStream(uri)) {
                        bmp = BitmapFactory.decodeStream(in);
                    }
                    if (bmp == null) return;
                    if (bmp.getConfig() != Bitmap.Config.ARGB_8888)
                        bmp = bmp.copy(Bitmap.Config.ARGB_8888, false);
                    ByteBuffer buf = ByteBuffer.allocate(bmp.getByteCount());
                    bmp.copyPixelsToBuffer(buf);
                    String chave = nome.replaceAll("\\.[^.]+$", "");
                    int w = bmp.getWidth(), h = bmp.getHeight();
                    byte[] pixels = buf.array();
                    glView.queueEvent(() -> nativeImportTexture(chave, w, h, pixels));
                } else if ("mapa".equals(tipoSeletor)) {
                    byte[] dados = lerUri(uri);
                    String conteudo = new String(dados, StandardCharsets.UTF_8);
                    glView.queueEvent(() -> nativeImportMap(conteudo));
                } else {
                    byte[] dados = lerUri(uri);
                    glView.queueEvent(() -> nativeImportAsset(nome, dados));
                }
            } catch (Exception e) {
                runOnUiThread(() ->
                        Toast.makeText(this, "Erro ao ler o arquivo", Toast.LENGTH_SHORT).show());
            }
        }).start();
    }

    private String nomeDoArquivo(Uri uri) {
        String nome = "arquivo";
        try (Cursor c = getContentResolver().query(uri, null, null, null, null)) {
            if (c != null && c.moveToFirst()) {
                int i = c.getColumnIndex(OpenableColumns.DISPLAY_NAME);
                if (i >= 0) nome = c.getString(i);
            }
        } catch (Exception ignored) { }
        return nome;
    }

    private byte[] lerUri(Uri uri) throws Exception {
        try (InputStream in = getContentResolver().openInputStream(uri)) {
            ByteArrayOutputStream out = new ByteArrayOutputStream();
            byte[] buf = new byte[65536];
            int n;
            while ((n = in.read(buf)) > 0) out.write(buf, 0, n);
            return out.toByteArray();
        }
    }

    private byte[] lerArquivo(File f) throws Exception {
        try (FileInputStream in = new FileInputStream(f)) {
            ByteArrayOutputStream out = new ByteArrayOutputStream();
            byte[] buf = new byte[65536];
            int n;
            while ((n = in.read(buf)) > 0) out.write(buf, 0, n);
            return out.toByteArray();
        }
    }
}
