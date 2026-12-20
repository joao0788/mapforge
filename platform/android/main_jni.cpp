// MAPFORGE — ponte JNI entre a casca Android (Java) e a engine C++.
// A casca só cuida de janela, toque, seletor de arquivos e diálogos;
// toda a engine/editor é C++ nativo.
#include <jni.h>
#include <android/log.h>
#include <string>
#include <vector>
#include <memory>
#include "../../editor/Editor.h"

#define LOGI(...) __android_log_print(ANDROID_LOG_INFO, "MAPFORGE", __VA_ARGS__)

namespace {
std::unique_ptr<mf::Editor> g_editor;
JavaVM* g_vm = nullptr;
jobject g_activity = nullptr;
jmethodID g_metodoSeletor = nullptr;
jmethodID g_metodoDownloads = nullptr;
jmethodID g_metodoTexto = nullptr;
jmethodID g_metodoToast = nullptr;

JNIEnv* pegarEnv(bool& precisaDetach) {
    JNIEnv* env = nullptr;
    precisaDetach = false;
    if (g_vm->GetEnv((void**)&env, JNI_VERSION_1_6) != JNI_OK) {
        if (g_vm->AttachCurrentThread(&env, nullptr) == JNI_OK) precisaDetach = true;
    }
    return env;
}
void chamarJavaString(jmethodID metodo, const std::string& valor) {
    if (!g_activity || !metodo) return;
    bool detach; JNIEnv* env = pegarEnv(detach);
    if (!env) return;
    jstring s = env->NewStringUTF(valor.c_str());
    env->CallVoidMethod(g_activity, metodo, s);
    env->DeleteLocalRef(s);
    if (env->ExceptionCheck()) env->ExceptionClear();
    if (detach) g_vm->DetachCurrentThread();
}
std::string jstringParaStd(JNIEnv* env, jstring s) {
    if (!s) return "";
    const char* c = env->GetStringUTFChars(s, nullptr);
    std::string r = c ? c : "";
    if (c) env->ReleaseStringUTFChars(s, c);
    return r;
}
} // namespace

extern "C" {

JNIEXPORT jint JNICALL JNI_OnLoad(JavaVM* vm, void*) {
    g_vm = vm;
    return JNI_VERSION_1_6;
}

JNIEXPORT void JNICALL
Java_com_b13_mapforge_MainActivity_nativeInit(JNIEnv* env, jobject activity, jstring pastaArquivos) {
    if (g_activity) env->DeleteGlobalRef(g_activity);
    g_activity = env->NewGlobalRef(activity);
    jclass cls = env->GetObjectClass(activity);
    g_metodoSeletor = env->GetMethodID(cls, "abrirSeletor", "(Ljava/lang/String;)V");
    g_metodoDownloads = env->GetMethodID(cls, "salvarNosDownloads", "(Ljava/lang/String;)V");
    g_metodoTexto = env->GetMethodID(cls, "pedirTexto", "(ILjava/lang/String;Ljava/lang/String;)V");
    g_metodoToast = env->GetMethodID(cls, "mostrarToast", "(Ljava/lang/String;)V");

    g_editor = std::make_unique<mf::Editor>();
    g_editor->plat.abrirSeletor = [](const std::string& tipo) { chamarJavaString(g_metodoSeletor, tipo); };
    g_editor->plat.salvarDownloads = [](const std::string& caminho) { chamarJavaString(g_metodoDownloads, caminho); };
    g_editor->plat.toast = [](const std::string& msg) { chamarJavaString(g_metodoToast, msg); };
    g_editor->plat.pedirTexto = [](int id, const std::string& titulo, const std::string& inicial) {
        if (!g_activity || !g_metodoTexto) return;
        bool detach; JNIEnv* e = pegarEnv(detach);
        if (!e) return;
        jstring t = e->NewStringUTF(titulo.c_str());
        jstring i = e->NewStringUTF(inicial.c_str());
        e->CallVoidMethod(g_activity, g_metodoTexto, id, t, i);
        e->DeleteLocalRef(t); e->DeleteLocalRef(i);
        if (e->ExceptionCheck()) e->ExceptionClear();
        if (detach) g_vm->DetachCurrentThread();
    };
    g_editor->inicializar(jstringParaStd(env, pastaArquivos));
    LOGI("MAPFORGE engine C++ inicializada");
}

JNIEXPORT void JNICALL
Java_com_b13_mapforge_MainActivity_nativeResize(JNIEnv*, jobject, jint w, jint h) {
    if (g_editor) g_editor->redimensionar(w, h);
}

JNIEXPORT void JNICALL
Java_com_b13_mapforge_MainActivity_nativeDraw(JNIEnv*, jobject, jfloat dt) {
    if (g_editor) g_editor->frame(dt);
}

JNIEXPORT void JNICALL
Java_com_b13_mapforge_MainActivity_nativeTouch(JNIEnv*, jobject, jint acao, jint id, jfloat x, jfloat y) {
    if (g_editor) g_editor->toque(acao, id, x, y);
}

JNIEXPORT void JNICALL
Java_com_b13_mapforge_MainActivity_nativeIcone(JNIEnv* env, jobject, jstring nome, jint w, jint h, jbyteArray rgba) {
    if (!g_editor || !rgba) return;
    jsize n = env->GetArrayLength(rgba);
    std::vector<uint8_t> dados(n);
    env->GetByteArrayRegion(rgba, 0, n, (jbyte*)dados.data());
    g_editor->registrarIcone(jstringParaStd(env, nome), dados.data(), w, h);
}

JNIEXPORT void JNICALL
Java_com_b13_mapforge_MainActivity_nativeImportAsset(JNIEnv* env, jobject, jstring nome, jbyteArray dados) {
    if (!g_editor || !dados) return;
    jsize n = env->GetArrayLength(dados);
    std::vector<uint8_t> bytes(n);
    env->GetByteArrayRegion(dados, 0, n, (jbyte*)bytes.data());
    g_editor->importarAssetBytes(jstringParaStd(env, nome), bytes);
}

JNIEXPORT void JNICALL
Java_com_b13_mapforge_MainActivity_nativeImportTexture(JNIEnv* env, jobject, jstring nome,
                                                       jint w, jint h, jbyteArray rgba) {
    if (!g_editor || !rgba) return;
    jsize n = env->GetArrayLength(rgba);
    std::vector<uint8_t> bytes(n);
    env->GetByteArrayRegion(rgba, 0, n, (jbyte*)bytes.data());
    g_editor->importarTexturaPixels(jstringParaStd(env, nome), bytes.data(), w, h);
}

JNIEXPORT void JNICALL
Java_com_b13_mapforge_MainActivity_nativeImportMap(JNIEnv* env, jobject, jstring conteudo) {
    if (g_editor) g_editor->importarMapaJson(jstringParaStd(env, conteudo));
}

JNIEXPORT void JNICALL
Java_com_b13_mapforge_MainActivity_nativeTextResult(JNIEnv* env, jobject, jint id, jstring texto) {
    if (g_editor) g_editor->textoRecebido(id, jstringParaStd(env, texto));
}

} // extern "C"
