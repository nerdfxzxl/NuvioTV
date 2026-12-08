#include <jni.h>
#include <pthread.h>
#include "layout.h"
#include "focus.h"
#include "catalog_wire.h"
#include "catalog_mailbox.h"
#include "home_action.h"
#include <stdio.h>
#ifdef REBORN_RENDERER_LINKED
#include "legacy_home_api.h"
#endif

/* The independent probe owns layout globals. Once the native renderer is
 * hosted, viewport changes must instead be queued to its render thread. */
static pthread_mutex_t viewport_lock = PTHREAD_MUTEX_INITIALIZER;

static void invalid(JNIEnv *env, const char *message) {
    jclass error = (*env)->FindClass(env, "java/lang/IllegalArgumentException");
    if (error) (*env)->ThrowNew(env, error, message);
}

JNIEXPORT jboolean JNICALL
Java_com_nuvio_tv_nativeui_LegacyNativeBridge_nativeRendererLinked(JNIEnv *env, jclass cls) {
    (void)env; (void)cls;
#ifdef REBORN_RENDERER_LINKED
    const RebornLegacyHomeApi *api = &reborn_legacy_home_api;
    return api->initialize && api->event && api->update && api->draw &&
           api->close && api->publish_catalog && api->focused_item &&
           api->consume_open && api->consume_menu && api->consume_clock;
#else
    return JNI_FALSE;
#endif
}

JNIEXPORT jfloatArray JNICALL
Java_com_nuvio_tv_nativeui_LegacyNativeBridge_nativeViewport(JNIEnv *env, jclass cls,
        jint width, jint height, jboolean mobile) {
    (void)cls;
    if (width <= 0 || height <= 0) {
        invalid(env, "Drawable dimensions must be positive");
        return NULL;
    }
    jfloat values[2];
    pthread_mutex_lock(&viewport_lock);
    layout_tela_definir(width, height);
    layout_modo_definir(mobile);
    values[0] = NV_TELA_W;
    values[1] = NV_TELA_H;
    pthread_mutex_unlock(&viewport_lock);
    jfloatArray out = (*env)->NewFloatArray(env, 2);
    if (out) (*env)->SetFloatArrayRegion(env, out, 0, 2, values);
    return out;
}

JNIEXPORT jintArray JNICALL
Java_com_nuvio_tv_nativeui_LegacyNativeBridge_nativeMoveFocus(JNIEnv *env, jclass cls,
        jintArray counts, jintArray remembered, jint row, jint column, jint dx, jint dy) {
    (void)cls;
    if (!counts || !remembered) {
        invalid(env, "Missing row state");
        return NULL;
    }
    jsize size = (*env)->GetArrayLength(env, counts);
    if (size < 1 || size > FOCUS_MAX_FILEIRAS ||
        (*env)->GetArrayLength(env, remembered) != size ||
        row < 0 || row >= size || dx < -1 || dx > 1 || dy < -1 || dy > 1 ||
        (dx != 0 && dy != 0)) {
        invalid(env, "Invalid focus state or direction");
        return NULL;
    }
    jint lengths[FOCUS_MAX_FILEIRAS], memory[FOCUS_MAX_FILEIRAS];
    (*env)->GetIntArrayRegion(env, counts, 0, size, lengths);
    (*env)->GetIntArrayRegion(env, remembered, 0, size, memory);
    if ((*env)->ExceptionCheck(env)) return NULL;
    for (int i = 0; i < size; ++i) {
        if (lengths[i] < 0 || memory[i] < 0) {
            invalid(env, "Negative row count or memory");
            return NULL;
        }
    }
    if (column < 0 || column >= lengths[row]) {
        invalid(env, "Focus must start on a real item");
        return NULL;
    }
    Foco state;
    focus_iniciar(&state, size, lengths);
    state.fileira = row;
    state.coluna = column;
    for (int i = 0; i < size; ++i) state.colunaLembrada[i] = memory[i];
    focus_mover(&state, dx, dy);
    jint result[FOCUS_MAX_FILEIRAS + 2];
    result[0] = state.fileira;
    result[1] = state.coluna;
    for (int i = 0; i < size; ++i) result[i + 2] = state.colunaLembrada[i];
    jintArray out = (*env)->NewIntArray(env, size + 2);
    if (out) (*env)->SetIntArrayRegion(env, out, 0, size + 2, result);
    return out;
}

JNIEXPORT jintArray JNICALL
Java_com_nuvio_tv_nativeui_LegacyNativeBridge_nativeInspectCatalog(JNIEnv *env, jclass cls, jbyteArray packet) {
    (void)cls;
    if (!packet || (*env)->GetArrayLength(env, packet) > REBORN_WIRE_MAX) {
        invalid(env, "Invalid catalog packet size"); return NULL;
    }
    jsize length = (*env)->GetArrayLength(env, packet);
    jbyte *bytes = (*env)->GetByteArrayElements(env, packet, NULL);
    if (!bytes) return NULL;
    RebornCatalog decoded = {0};
    int ok = reborn_catalog_decode((const unsigned char *)bytes, (size_t)length,
                                  "/fixture-cache", &decoded);
    (*env)->ReleaseByteArrayElements(env, packet, bytes, JNI_ABORT);
    if (!ok) { invalid(env, "Malformed catalog packet"); return NULL; }
    jint stats[6] = {decoded.row_count, decoded.item_count, 0, 0, 0, 0};
    if (decoded.item_count) {
        const CatItem *first = &decoded.items[0];
        stats[2] = first->progresso; stats[3] = first->nota;
        stats[4] = (jint)strlen(first->titulo); stats[5] = (jint)strlen(first->imdb);
    }
    reborn_catalog_free(&decoded);
    jintArray out = (*env)->NewIntArray(env, 6);
    if (out) (*env)->SetIntArrayRegion(env, out, 0, 6, stats);
    return out;
}

/* These methods do not access Legacy UI globals. The render loop takes the
 * newest validated snapshot and acknowledges only after publishing it. */
JNIEXPORT jboolean JNICALL
Java_com_nuvio_tv_nativeui_LegacyNativeBridge_nativeBeginCatalog(JNIEnv *env,jclass cls,jlong generation) {
    (void)env; (void)cls;
    if(generation<=0 || !rb_catalog_begin((uint64_t)generation)) return JNI_FALSE;
    rb_action_clear(); return JNI_TRUE;
}
JNIEXPORT jboolean JNICALL
Java_com_nuvio_tv_nativeui_LegacyNativeBridge_nativeSubmitCatalog(JNIEnv *env,jclass cls,jbyteArray packet,jstring root) {
    (void)cls;
    if(!packet || !root || (*env)->GetArrayLength(env,packet)>REBORN_WIRE_MAX) {
        invalid(env,"Invalid catalog submission"); return JNI_FALSE;
    }
    jsize len=(*env)->GetArrayLength(env,packet);
    const char *path=(*env)->GetStringUTFChars(env,root,NULL);
    if(!path) return JNI_FALSE;
    jbyte *bytes=(*env)->GetByteArrayElements(env,packet,NULL);
    if(!bytes) { (*env)->ReleaseStringUTFChars(env,root,path); return JNI_FALSE; }
    RebornCatalog decoded={0};
    int ok=reborn_catalog_decode((const unsigned char *)bytes,(size_t)len,path,&decoded);
    (*env)->ReleaseByteArrayElements(env,packet,bytes,JNI_ABORT);
    (*env)->ReleaseStringUTFChars(env,root,path);
    if(!ok) { invalid(env,"Malformed catalog submission"); return JNI_FALSE; }
    int accepted=rb_catalog_offer(&decoded);
    reborn_catalog_free(&decoded);
    return accepted?JNI_TRUE:JNI_FALSE;
}
JNIEXPORT jlongArray JNICALL
Java_com_nuvio_tv_nativeui_LegacyNativeBridge_nativeAppliedCatalog(JNIEnv *env,jclass cls) {
    (void)cls; uint64_t g,s;
    rb_catalog_applied(&g,&s);
    jlong values[2]={(jlong)g,(jlong)s};
    jlongArray out=(*env)->NewLongArray(env,2);
    if(out) (*env)->SetLongArrayRegion(env,out,0,2,values);
    return out;
}

JNIEXPORT jobjectArray JNICALL
Java_com_nuvio_tv_nativeui_LegacyNativeBridge_nativePollAction(JNIEnv *env,jclass cls) {
    (void)cls; RbHomeAction a={0};
    if(!rb_action_take(&a)) return NULL;
    uint64_t g,s; rb_catalog_applied(&g,&s);
    if(a.generation!=g || a.sequence!=s) return NULL;
    char gen[32],seq[32],kind[16],season[16],episode[16];
    snprintf(gen,sizeof gen,"%llu",(unsigned long long)a.generation);
    snprintf(seq,sizeof seq,"%llu",(unsigned long long)a.sequence);
    snprintf(kind,sizeof kind,"%d",a.kind);
    snprintf(season,sizeof season,"%d",a.season);
    snprintf(episode,sizeof episode,"%d",a.episode);
    const char *values[]={gen,seq,kind,a.row,a.id,a.type,season,episode};
    jclass string=(*env)->FindClass(env,"java/lang/String");
    if(!string) return NULL;
    jobjectArray result=(*env)->NewObjectArray(env,8,string,NULL);
    if(!result) return NULL;
    for(int i=0;i<8;i++) {
        jstring v=(*env)->NewStringUTF(env,values[i]);
        if(!v) return NULL;
        (*env)->SetObjectArrayElement(env,result,i,v);
        (*env)->DeleteLocalRef(env,v);
        if((*env)->ExceptionCheck(env)) return NULL;
    }
    return result;
}
