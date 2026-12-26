/* //device/libs/android_runtime/android_util_Log.cpp
**
** Copyright 2006, The Android Open Source Project
**
** Licensed under the Apache License, Version 2.0 (the "License");
** you may not use this file except in compliance with the License.
** You may obtain a copy of the License at
**
**     http://www.apache.org/licenses/LICENSE-2.0
**
** Unless required by applicable law or agreed to in writing, software
** distributed under the License is distributed on an "AS IS" BASIS,
** WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
** See the License for the specific language governing permissions and
** limitations under the License.
*/

#define LOG_NAMESPACE "log.tag."
#define LOG_TAG "Log_println"

#include <assert.h>
#include <cutils/properties.h>
#include <utils/Log.h>
#include <string.h>

#include "jni.h"
#include "JNIHelp.h"
#include "utils/misc.h"
#include "android_runtime/AndroidRuntime.h"
#include "android_util_Log.h"

#define MIN(a,b) ((a<b)?a:b)

namespace android {

enum LevelIndex { kVerbose, kDebug, kInfo, kWarn, kError, kAssert, LEVEL_COUNT };
static jint levels[LEVEL_COUNT];

static int toLevel(const char* value)
{
    switch (value[0]) {
        case 'V': return levels[kVerbose];
        case 'D': return levels[kDebug];
        case 'I': return levels[kInfo];
        case 'W': return levels[kWarn];
        case 'E': return levels[kError];
        case 'A': return levels[kAssert];
        case 'S': return -1; // SUPPRESS
    }
    return levels[kInfo];
}

static jboolean isLoggable(const char* tag, size_t length, jint level) {
    char key[PROPERTY_KEY_MAX];
    if (length > sizeof(key) - sizeof(LOG_NAMESPACE)) {
        return false;
    }
    memcpy(key, LOG_NAMESPACE, sizeof(LOG_NAMESPACE) - 1);
    memcpy(key + sizeof(LOG_NAMESPACE) - 1, tag, length + 1);

    char buf[PROPERTY_VALUE_MAX];
    property_get(key, buf, "");

    int logLevel = toLevel(buf);
    return logLevel >= 0 && level >= logLevel;
}

static jboolean android_util_Log_isLoggable(JNIEnv* env, jobject clazz, jstring tag, jint level)
{
    if (tag == NULL) {
        return false;
    }

    const char* chars = env->GetStringUTFChars(tag, NULL);
    if (!chars) {
        return false;
    }

    jboolean result = false;
    const size_t length = strlen(chars);
    if (length > PROPERTY_KEY_MAX - sizeof(LOG_NAMESPACE)) {
        char buf2[200];
        snprintf(buf2, sizeof(buf2), "Log tag \"%s\" exceeds limit of %d characters\n",
                chars, PROPERTY_KEY_MAX - sizeof(LOG_NAMESPACE));

        jniThrowException(env, "java/lang/IllegalArgumentException", buf2);
    } else {
        result = isLoggable(chars, length, level);
    }

    env->ReleaseStringUTFChars(tag, chars);
    return result;
}

bool android_util_Log_isVerboseLogEnabled(const char* tag) {
    return isLoggable(tag, strlen(tag), levels[kVerbose]);
}

/*
 * In class android.util.Log:
 *  public static native int println_native(int buffer, int priority, String tag, String msg)
 */
static jint android_util_Log_println_native(JNIEnv* env, jobject clazz,
        jint bufID, jint priority, jstring tagObj, jstring msgObj)
{
    const char* tag = NULL;
    const char* msg = NULL;

    if (msgObj == NULL) {
        jniThrowNullPointerException(env, "println needs a message");
        return -1;
    }

    if (bufID < 0 || bufID >= LOG_ID_MAX) {
        jniThrowNullPointerException(env, "bad bufID");
        return -1;
    }

    if (tagObj != NULL)
        tag = env->GetStringUTFChars(tagObj, NULL);
    msg = env->GetStringUTFChars(msgObj, NULL);

    int res = __android_log_buf_write(bufID, (android_LogPriority)priority, tag, msg);

    if (tag != NULL)
        env->ReleaseStringUTFChars(tagObj, tag);
    env->ReleaseStringUTFChars(msgObj, msg);

    return res;
}

/*
 * JNI registration.
 */
static JNINativeMethod gMethods[] = {
    /* name, signature, funcPtr */
    { "isLoggable",      "(Ljava/lang/String;I)Z", (void*) android_util_Log_isLoggable },
    { "println_native",  "(IILjava/lang/String;Ljava/lang/String;)I", (void*) android_util_Log_println_native },
};

int register_android_util_Log(JNIEnv* env)
{
    jclass clazz = env->FindClass("android/util/Log");

    if (clazz == NULL) {
        ALOGE("Can't find android/util/Log");
        return -1;
    }

    static const char* const names[] = {
        "VERBOSE", "DEBUG", "INFO", "WARN", "ERROR", "ASSERT"
    };
    for (size_t i = 0; i < NELEM(names); ++i) {
        levels[i] = env->GetStaticIntField(clazz, env->GetStaticFieldID(clazz, names[i], "I"));
    }

    return AndroidRuntime::registerNativeMethods(env, "android/util/Log", gMethods, NELEM(gMethods));
}

}; // namespace android
