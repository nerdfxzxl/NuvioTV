#include "runtime.h"
#include <jni.h>
#include <EGL/egl.h>
#include <math.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    JavaVM *vm;jobject owner;jmethodID decode,action;RhRuntime *runtime;EGLContext context;
} Host;
static Host *host(jlong h){return (Host *)(uintptr_t)h;}
static JNIEnv *env_for(Host *h,int *attached){
    JNIEnv *e=NULL;*attached=0;
    jint rc=(*h->vm)->GetEnv(h->vm,(void **)&e,JNI_VERSION_1_6);
    if(rc==JNI_EDETACHED){
        if((*h->vm)->AttachCurrentThread(h->vm,&e,NULL)!=JNI_OK)return NULL;
        *attached=1;
    }else if(rc!=JNI_OK)return NULL;
    return e;
}
static void finish(Host *h,JNIEnv *e,int attached){
    if((*e)->ExceptionCheck(e))(*e)->ExceptionClear(e);
    if(attached)(*h->vm)->DetachCurrentThread(h->vm);
}
static unsigned read32(const unsigned char *p){return (unsigned)p[0]<<24|(unsigned)p[1]<<16|(unsigned)p[2]<<8|p[3];}
static RhPixels decode(void *user,uint64_t epoch,uint64_t revision,const char *key,int limit){
    Host *h=user;int attached;JNIEnv *e=env_for(h,&attached);RhPixels result={0};
    if(!e)return result;
    if((*e)->PushLocalFrame(e,4)<0){finish(h,e,attached);return result;}
    jstring k=(*e)->NewStringUTF(e,key);
    jbyteArray a=k?(jbyteArray)(*e)->CallObjectMethod(e,h->owner,h->decode,(jlong)epoch,(jlong)revision,k,(jint)limit):NULL;
    if(a&&!(*e)->ExceptionCheck(e)){
        jsize n=(*e)->GetArrayLength(e,a);
        if(n>=8&&n<=8+1920*1920*4){
            unsigned char header[8];(*e)->GetByteArrayRegion(e,a,0,8,(jbyte *)header);
            unsigned w=read32(header),height=read32(header+4);
            if(!(*e)->ExceptionCheck(e)&&w>0&&w<=(unsigned)limit&&height>0&&height<=1920&&
                (uint64_t)w*height*4+8==(uint64_t)n){
                unsigned char *p=malloc((size_t)n-8);
                if(p){(*e)->GetByteArrayRegion(e,a,8,n-8,(jbyte *)p);
                    if(!(*e)->ExceptionCheck(e))result=(RhPixels){p,(int)w,(int)height};else free(p);}
            }
        }
    }
    (*e)->PopLocalFrame(e,NULL);finish(h,e,attached);return result;
}
static void action(void *user,const RhServiceAction *a){
    Host *h=user;int attached;JNIEnv *e=env_for(h,&attached);
    if(!e)return;
    (*e)->CallVoidMethod(e,h->owner,h->action,(jlong)a->epoch,(jlong)a->revision,(jint)a->kind,(jint)a->row,(jint)a->col);
    finish(h,e,attached);
}
static int config(JNIEnv *e,jfloatArray values,jint flags,RhRenderConfig *cfg){
    if(!values||(*e)->GetArrayLength(e,values)!=8)return 0;
    jfloat x[8];(*e)->GetFloatArrayRegion(e,values,0,8,x);
    if((*e)->ExceptionCheck(e))return 0;
    for(int i=0;i<8;i++)if(!isfinite(x[i]))return 0;
    if(x[0]<120||x[1]<120||x[0]>8192||x[1]>8192||x[2]<0||x[3]>x[0]||x[3]-x[2]<120)return 0;
    for(int i=4;i<8;i++)if(x[i]<.25f||x[i]>4)return 0;
    *cfg=(RhRenderConfig){{x[0],x[1],x[2],x[3],x[4],x[5],x[6],x[7],
        !!(flags&1),!!(flags&2),!!(flags&4),!!(flags&8)},!!(flags&16),!!(flags&32),!!(flags&64),!!(flags&128)};
    return 1;
}
static int valid_context(Host *h){return h->context!=EGL_NO_CONTEXT&&eglGetCurrentContext()==h->context;}
#define JNI_FN(name) Java_com_nuvio_tv_nativeui_NativeHomeEngine_##name
JNIEXPORT jlong JNICALL JNI_FN(nativeCreate)(JNIEnv *e,jobject obj,jfloatArray values,jint flags){
    RhRenderConfig cfg;if(!config(e,values,flags,&cfg))return 0;
    Host *h=calloc(1,sizeof *h);if(!h)return 0;
    if((*e)->GetJavaVM(e,&h->vm)!=JNI_OK){free(h);return 0;}
    jclass cls=(*e)->GetObjectClass(e,obj);
    h->decode=(*e)->GetMethodID(e,cls,"decodeArtwork","(JJLjava/lang/String;I)[B");
    if(!h->decode){free(h);return 0;}
    h->action=(*e)->GetMethodID(e,cls,"deliverAction","(JJIII)V");
    if(!h->action){free(h);return 0;}
    h->owner=(*e)->NewGlobalRef(e,obj);if(!h->owner){free(h);return 0;}
    h->runtime=rh_runtime_create(&cfg,(RhRuntimeCallbacks){decode,action,h});
    if(!h->runtime){(*e)->DeleteGlobalRef(e,h->owner);free(h);return 0;}
    rh_runtime_presentation(h->runtime,(unsigned)flags>>8);
    return (jlong)(uintptr_t)h;
}
JNIEXPORT jboolean JNICALL JNI_FN(nativeConfigure)(JNIEnv *e,jobject obj,jlong handle,jfloatArray values,jint flags){
    (void)obj;Host *h=host(handle);RhRenderConfig cfg;
    if(!h||!config(e,values,flags,&cfg)||!rh_runtime_configure(h->runtime,&cfg))return JNI_FALSE;
    rh_runtime_presentation(h->runtime,(unsigned)flags>>8);return JNI_TRUE;
}
JNIEXPORT jboolean JNICALL JNI_FN(nativeAttach)(JNIEnv *e,jobject obj,jlong handle,jobjectArray fonts,jlong gpu,jlong cpu){
    (void)obj;Host *h=host(handle);
    if(!h||eglGetCurrentContext()==EGL_NO_CONTEXT||!fonts||(*e)->GetArrayLength(e,fonts)!=6||
        gpu<=0||cpu<=0||gpu>256LL*1024*1024||cpu>256LL*1024*1024)return JNI_FALSE;
    if(h->context!=EGL_NO_CONTEXT){rh_runtime_detach(h->runtime,valid_context(h));h->context=EGL_NO_CONTEXT;}
    jstring refs[6]={0};const char *paths[6]={0};int ok=1;
    for(int i=0;i<6;i++){
        refs[i]=(jstring)(*e)->GetObjectArrayElement(e,fonts,i);
        if(refs[i]){paths[i]=(*e)->GetStringUTFChars(e,refs[i],NULL);if(!paths[i]){ok=0;break;}}
    }
    if(ok)ok=rh_runtime_attach(h->runtime,paths,(size_t)gpu,(size_t)cpu);
    for(int i=0;i<6;i++){if(paths[i])(*e)->ReleaseStringUTFChars(e,refs[i],paths[i]);if(refs[i])(*e)->DeleteLocalRef(e,refs[i]);}
    if(ok)h->context=eglGetCurrentContext();
    return ok?JNI_TRUE:JNI_FALSE;
}
JNIEXPORT void JNICALL JNI_FN(nativeDetach)(JNIEnv *e,jobject obj,jlong handle){
    (void)e;(void)obj;Host *h=host(handle);if(!h)return;
    rh_runtime_detach(h->runtime,valid_context(h));h->context=EGL_NO_CONTEXT;
}
JNIEXPORT void JNICALL JNI_FN(nativeDestroy)(JNIEnv *e,jobject obj,jlong handle){
    (void)obj;Host *h=host(handle);if(!h)return;
    rh_runtime_destroy(h->runtime,valid_context(h));(*e)->DeleteGlobalRef(e,h->owner);free(h);
}
JNIEXPORT jboolean JNICALL JNI_FN(nativeBegin)(JNIEnv *e,jobject obj,jlong handle,jlong epoch){
    (void)e;(void)obj;Host *h=host(handle);return h&&epoch>0&&rh_runtime_begin(h->runtime,(uint64_t)epoch);
}
JNIEXPORT jboolean JNICALL JNI_FN(nativeSubmit)(JNIEnv *e,jobject obj,jlong handle,jbyteArray wire){
    (void)obj;Host *h=host(handle);if(!h||!wire)return JNI_FALSE;
    jsize n=(*e)->GetArrayLength(e,wire);if(n<=0||(uint32_t)n>RH_WIRE_MAX)return JNI_FALSE;
    jbyte *p=(*e)->GetByteArrayElements(e,wire,NULL);if(!p)return JNI_FALSE;
    int ok=rh_runtime_submit(h->runtime,p,(size_t)n);(*e)->ReleaseByteArrayElements(e,wire,p,JNI_ABORT);return ok;
}
JNIEXPORT jlongArray JNICALL JNI_FN(nativeFrame)(JNIEnv *e,jobject obj,jlong handle,jint w,jint height,jlong now,jfloat dt){
    (void)obj;Host *h=host(handle);RhRuntimeFrame f;
    if(!h||!valid_context(h)||!rh_runtime_frame(h->runtime,w,height,(uint32_t)now,dt,&f)){
        jclass cls=(*e)->FindClass(e,"java/lang/IllegalStateException");
        if(cls)(*e)->ThrowNew(e,cls,"Native Home frame failed");
        return NULL;
    }
    if(!f.revision)return NULL;
    jlong values[2]={(jlong)f.epoch,(jlong)f.revision};jlongArray a=(*e)->NewLongArray(e,2);
    if(a)(*e)->SetLongArrayRegion(e,a,0,2,values);
    return a;
}
JNIEXPORT jint JNICALL JNI_FN(nativeKey)(JNIEnv *e,jobject obj,jlong handle,jint key,jboolean down,jint repeat,jboolean menu_top){
    (void)e;(void)obj;Host *h=host(handle);
    return h?(jint)rh_runtime_key(h->runtime,(RhHomeKey)key,down,repeat,menu_top):RH_HOME_NONE;
}
JNIEXPORT jboolean JNICALL JNI_FN(nativeActivate)(JNIEnv *e,jobject obj,jlong handle,jboolean long_press){
    (void)e;(void)obj;Host *h=host(handle);return h&&rh_runtime_activate(h->runtime,long_press);
}
JNIEXPORT jboolean JNICALL JNI_FN(nativeRequest)(JNIEnv *e,jobject obj,jlong handle,jint kind,jint row,jint col){
    (void)e;(void)obj;Host *h=host(handle);return h&&rh_runtime_request(h->runtime,kind,row,col);
}

JNIEXPORT void JNICALL JNI_FN(nativeTouch)(JNIEnv *e,jobject obj,jlong handle,jboolean mode,jint event,jlong finger,jfloat x,jfloat y,jlong now){
    (void)e;(void)obj;Host *h=host(handle);if(h&&event>=0&&event<=3&&isfinite(x)&&isfinite(y))
        rh_runtime_touch(h->runtime,mode,event,finger,x,y,(uint32_t)now);
}
JNIEXPORT void JNICALL JNI_FN(nativeCancelInput)(JNIEnv *e,jobject obj,jlong handle){
    (void)e;(void)obj;Host *h=host(handle);if(h)rh_runtime_cancel_input(h->runtime);
}
JNIEXPORT void JNICALL JNI_FN(nativeVideoFrame)(JNIEnv *e,jobject obj,jlong handle,jstring token,jint texture,jfloatArray transform,jfloat aspect,jboolean ready){
    (void)obj;Host *h=host(handle);if(!h)return;
    if(!token||!texture||!transform||(*e)->GetArrayLength(e,transform)!=16){rh_runtime_video(h->runtime,NULL,0,NULL,0,0);return;}
    const char *id=(*e)->GetStringUTFChars(e,token,NULL);if(!id)return;
    jfloat m[16];(*e)->GetFloatArrayRegion(e,transform,0,16,m);
    if(!(*e)->ExceptionCheck(e))rh_runtime_video(h->runtime,id,(GLuint)texture,m,aspect,ready);
    (*e)->ReleaseStringUTFChars(e,token,id);
}
JNIEXPORT void JNICALL JNI_FN(nativeTop)(JNIEnv *e,jobject obj,jlong handle){
    (void)e;(void)obj;Host *h=host(handle);if(h)rh_runtime_top(h->runtime);
}

JNIEXPORT void JNICALL JNI_FN(nativeSidebarMode)(JNIEnv *e,jobject obj,jlong handle,jint selected,jint backdrop){(void)e;(void)obj;Host *h=host(handle);if(h&&valid_context(h))rh_runtime_sidebar_mode(h->runtime,selected,(GLuint)backdrop);}

JNIEXPORT jfloatArray JNICALL JNI_FN(nativeSidebarPillBounds)(JNIEnv *e,jobject obj,jlong handle){
    (void)obj;Host *h=host(handle);float p[4];if(!h||!valid_context(h)||!rh_runtime_sidebar_pill_bounds(h->runtime,p))return NULL;
    jfloatArray a=(*e)->NewFloatArray(e,4);if(a)(*e)->SetFloatArrayRegion(e,a,0,4,p);return a;
}

JNIEXPORT void JNICALL JNI_FN(nativeDepth)(JNIEnv *e,jobject obj,jlong handle,jint mask,jint edge,jint sheen,jint coverage){(void)e;(void)obj;Host *h=host(handle);if(h)rh_runtime_depth(h->runtime,mask,edge,sheen,coverage);}

JNIEXPORT void JNICALL JNI_FN(nativeMenuMask)(JNIEnv *e,jobject obj,jlong handle,jint mask){(void)e;(void)obj;Host *h=host(handle);if(h)rh_runtime_menu_mask(h->runtime,mask);}

JNIEXPORT void JNICALL JNI_FN(nativeProfile)(JNIEnv *e,jobject obj,jlong handle,jstring name,jstring avatar,jint color,jint accent){
    (void)obj;Host *h=host(handle);if(!h)return;
    const char *n=name?(*e)->GetStringUTFChars(e,name,NULL):NULL;
    const char *a=avatar?(*e)->GetStringUTFChars(e,avatar,NULL):NULL;
    if(!(*e)->ExceptionCheck(e)){rh_runtime_profile(h->runtime,n,a,(unsigned)color);rh_runtime_accent(h->runtime,(unsigned)accent);}
    if(n)(*e)->ReleaseStringUTFChars(e,name,n);
    if(a)(*e)->ReleaseStringUTFChars(e,avatar,a);
}
JNIEXPORT void JNICALL JNI_FN(nativeHold)(JNIEnv *e,jobject obj,jlong handle,jboolean down,jlong now,jboolean channel){
    (void)e;(void)obj;Host *h=host(handle);if(h)rh_runtime_host_hold_kind(h->runtime,down,(uint32_t)now,channel);
}
JNIEXPORT void JNICALL JNI_FN(nativeOpenAux)(JNIEnv *e,jobject obj,jlong handle,jint mode){(void)e;(void)obj;Host *h=host(handle);if(h)rh_runtime_open_aux(h->runtime,mode);}

JNIEXPORT void JNICALL JNI_FN(nativeClockState)(JNIEnv *e,jobject obj,jlong handle,jint flags,jint state){(void)e;(void)obj;Host *h=host(handle);if(h)rh_runtime_clock_state(h->runtime,flags,state);}
JNIEXPORT void JNICALL JNI_FN(nativeClockCommand)(JNIEnv *e,jobject obj,jlong handle,jboolean held){(void)e;(void)obj;Host *h=host(handle);if(h)rh_runtime_clock_command(h->runtime,held);}
