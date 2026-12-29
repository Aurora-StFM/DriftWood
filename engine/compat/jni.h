/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Stand-in for the JDK's jni.h, so LatinIME's engine builds without Java.
 *
 * A handful of LatinIME's classes still mention JNI types in their headers,
 * and their Java-facing functions call JNIEnv methods. DriftWood never calls
 * those functions (it uses the plain-array entry points instead), so the
 * types only need to exist and every JNIEnv method aborts if reached.
 */
#ifndef DRIFTWOOD_COMPAT_JNI_H
#define DRIFTWOOD_COMPAT_JNI_H

#include <cstdint>
#include <cstdio>
#include <cstdlib>

typedef int32_t jint;
typedef int64_t jlong;
typedef int8_t jbyte;
typedef uint8_t jboolean;
typedef uint16_t jchar;
typedef int16_t jshort;
typedef float jfloat;
typedef double jdouble;
typedef jint jsize;

struct _jobject {};
typedef _jobject *jobject;
typedef jobject jclass;
typedef jobject jstring;
typedef jobject jarray;
typedef jarray jobjectArray;
typedef jarray jbooleanArray;
typedef jarray jbyteArray;
typedef jarray jcharArray;
typedef jarray jshortArray;
typedef jarray jintArray;
typedef jarray jlongArray;
typedef jarray jfloatArray;
typedef jarray jdoubleArray;
typedef jobject jthrowable;
struct _jmethodID {};
typedef _jmethodID *jmethodID;
struct _jfieldID {};
typedef _jfieldID *jfieldID;

#define JNI_FALSE 0
#define JNI_TRUE 1
#define JNI_OK 0
#define JNI_ERR (-1)
#define JNI_ABORT 2
#define JNI_VERSION_1_6 0x00010006
#define JNIEXPORT __attribute__((visibility("default")))
#define JNICALL

namespace driftwood_jni {
[[noreturn]] inline void unreachable(const char *what) {
    std::fprintf(stderr, "driftwood: JNI function %s called; this build has no Java\n", what);
    std::abort();
}
// Converts to whatever the caller expects; never actually produced.
struct Any {
    template <typename T> operator T() const { unreachable("(result)"); }
};
} // namespace driftwood_jni

#define DRIFTWOOD_JNI_STUB(name) \
    template <typename... Args> driftwood_jni::Any name(Args...) { \
        driftwood_jni::unreachable(#name); \
    }

struct _JNIEnv {
    DRIFTWOOD_JNI_STUB(CallBooleanMethod)
    DRIFTWOOD_JNI_STUB(CallStaticIntMethod)
    DRIFTWOOD_JNI_STUB(CallStaticVoidMethod)
    DRIFTWOOD_JNI_STUB(CallVoidMethod)
    DRIFTWOOD_JNI_STUB(DeleteLocalRef)
    DRIFTWOOD_JNI_STUB(ExceptionCheck)
    DRIFTWOOD_JNI_STUB(ExceptionClear)
    DRIFTWOOD_JNI_STUB(FindClass)
    DRIFTWOOD_JNI_STUB(GetArrayLength)
    DRIFTWOOD_JNI_STUB(GetBooleanArrayRegion)
    DRIFTWOOD_JNI_STUB(GetFloatArrayRegion)
    DRIFTWOOD_JNI_STUB(GetIntArrayRegion)
    DRIFTWOOD_JNI_STUB(GetMethodID)
    DRIFTWOOD_JNI_STUB(GetObjectArrayElement)
    DRIFTWOOD_JNI_STUB(GetStaticMethodID)
    DRIFTWOOD_JNI_STUB(GetStringLength)
    DRIFTWOOD_JNI_STUB(GetStringUTFLength)
    DRIFTWOOD_JNI_STUB(GetStringUTFRegion)
    DRIFTWOOD_JNI_STUB(NewBooleanArray)
    DRIFTWOOD_JNI_STUB(NewIntArray)
    DRIFTWOOD_JNI_STUB(NewObject)
    DRIFTWOOD_JNI_STUB(NewObjectArray)
    DRIFTWOOD_JNI_STUB(NewStringUTF)
    DRIFTWOOD_JNI_STUB(SetBooleanArrayRegion)
    DRIFTWOOD_JNI_STUB(SetFloatArrayRegion)
    DRIFTWOOD_JNI_STUB(SetIntArrayRegion)
    DRIFTWOOD_JNI_STUB(SetObjectArrayElement)
};
typedef _JNIEnv JNIEnv;

#undef DRIFTWOOD_JNI_STUB

#endif // DRIFTWOOD_COMPAT_JNI_H
