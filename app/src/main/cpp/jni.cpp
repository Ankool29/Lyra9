// Sortie audio Oboe (faible latence) et pont JNI vers com.ankool29.lyra9.Moteur
#include <jni.h>
#include <oboe/Oboe.h>

#include <memory>
#include <mutex>

#include "moteur.h"

namespace {
lyra::Moteur gMoteur;

class Sortie : public oboe::AudioStreamDataCallback, public oboe::AudioStreamErrorCallback {
public:
    bool ouvrir() {
        std::lock_guard<std::mutex> l(verrou);
        voulu = true;
        return ouvrirFlux();
    }

    void fermer() {
        std::lock_guard<std::mutex> l(verrou);
        voulu = false;
        if (flux) {
            flux->stop();
            flux->close();
            reglage.reset();
            flux.reset();
        }
    }

    int frequence() {
        std::lock_guard<std::mutex> l(verrou);
        return flux ? flux->getSampleRate() : 0;
    }

    oboe::DataCallbackResult onAudioReady(oboe::AudioStream* s, void* d, int32_t n) override {
        gMoteur.rendre(static_cast<float*>(d), n, (float)s->getSampleRate());
        if (reglage) reglage->tune();
        return oboe::DataCallbackResult::Continue;
    }

    // Casque branché ou débranché : on rouvre sur la nouvelle sortie, sauf si l'app est quittée.
    void onErrorAfterClose(oboe::AudioStream*, oboe::Result) override {
        std::lock_guard<std::mutex> l(verrou);
        reglage.reset();
        flux.reset();
        if (voulu) ouvrirFlux();
    }

private:
    bool ouvrirFlux() {
        if (flux) return true;
        oboe::AudioStreamBuilder b;
        b.setDirection(oboe::Direction::Output)
            ->setPerformanceMode(oboe::PerformanceMode::LowLatency)
            ->setSharingMode(oboe::SharingMode::Exclusive)
            ->setUsage(oboe::Usage::Media)
            ->setFormat(oboe::AudioFormat::Float)
            ->setChannelCount(oboe::ChannelCount::Stereo)
            ->setFormatConversionAllowed(true)
            ->setChannelConversionAllowed(true)
            ->setDataCallback(this)
            ->setErrorCallback(this);
        std::shared_ptr<oboe::AudioStream> s;
        if (b.openStream(s) != oboe::Result::OK) return false;
        s->setBufferSizeInFrames(2 * s->getFramesPerBurst());
        reglage = std::make_unique<oboe::LatencyTuner>(*s);
        if (s->requestStart() != oboe::Result::OK) {
            s->close();
            reglage.reset();
            return false;
        }
        flux = s;
        return true;
    }

    std::mutex verrou;
    bool voulu = false;
    std::shared_ptr<oboe::AudioStream> flux;
    std::unique_ptr<oboe::LatencyTuner> reglage;
};

Sortie gSortie;
}  // namespace

extern "C" {
JNIEXPORT jboolean JNICALL Java_com_ankool29_lyra9_Moteur_demarrer(JNIEnv*, jobject) { return gSortie.ouvrir(); }
JNIEXPORT void JNICALL Java_com_ankool29_lyra9_Moteur_arreter(JNIEnv*, jobject) { gSortie.fermer(); }
JNIEXPORT void JNICALL Java_com_ankool29_lyra9_Moteur_param(JNIEnv*, jobject, jint i, jfloat x) { gMoteur.param(i, x); }
JNIEXPORT void JNICALL Java_com_ankool29_lyra9_Moteur_capteur(JNIEnv*, jobject, jint v, jfloat f) { gMoteur.capteur(v, f); }
JNIEXPORT void JNICALL Java_com_ankool29_lyra9_Moteur_couper(JNIEnv*, jobject) { gMoteur.couper(); }
JNIEXPORT jint JNICALL Java_com_ankool29_lyra9_Moteur_frequence(JNIEnv*, jobject) { return gSortie.frequence(); }
JNIEXPORT void JNICALL Java_com_ankool29_lyra9_Moteur_enregistrer(JNIEnv*, jobject, jboolean oui) { gMoteur.enregistrer(oui); }
JNIEXPORT jboolean JNICALL Java_com_ankool29_lyra9_Moteur_aDeborde(JNIEnv*, jobject) { return gMoteur.aDeborde(); }
JNIEXPORT jint JNICALL Java_com_ankool29_lyra9_Moteur_lireEnregistrement(JNIEnv* env, jobject, jfloatArray t) {
    float b[4096];
    const int n = gMoteur.lireEnregistrement(b, std::min<int>(4096, env->GetArrayLength(t)));
    env->SetFloatArrayRegion(t, 0, n, b);
    return n;
}
JNIEXPORT void JNICALL Java_com_ankool29_lyra9_Moteur_niveaux(JNIEnv* env, jobject, jfloatArray t) {
    float n[lyra::VOIX + 1];
    for (int v = 0; v < lyra::VOIX; ++v) n[v] = gMoteur.niveauVoix(v);
    n[lyra::VOIX] = gMoteur.niveauLfo();
    env->SetFloatArrayRegion(t, 0, lyra::VOIX + 1, n);
}
}
