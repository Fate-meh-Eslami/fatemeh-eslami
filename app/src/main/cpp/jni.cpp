#include <jni.h>
#include <unistd.h>
int serverMain();
extern "C" JNIEXPORT void JNICALL
Java_ir_student_hamrah_MainActivity_startServer(JNIEnv* env, jobject, jstring dir) {
    const char* d = env->GetStringUTFChars(dir, nullptr);
    chdir(d);
    env->ReleaseStringUTFChars(dir, d);
    serverMain(); // سرور C++ داخل خود گوشی
}
