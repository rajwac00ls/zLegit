#pragma once
#include <Windows.h>
#include <jni.h>
#include <atomic>
#include <string>
#include "Mappings.hpp"

namespace zLegit {

class JvmBridge {
public:
    bool InitOnRenderThread();
    void Shutdown();

    // Must be called ONLY from the Render/Client thread (inside wglSwapBuffers hook)
    void TickOnRenderThread(bool windowFocused);

    void NotifyLeftClick();

    bool IsAttached() const { return initialized_; }
    bool IsInWorld() const { return inWorld_.load(); }
    MappingType GetMappingType() const { return mappingType_; }
    const char* GetMappingName() const;
    const std::string& GetStatusText() const { return statusText_; }
    int GetCrystalAutoHitCount() const { return crystalAutoHitCount_.load(); }
    int GetTriggerHitsCount() const { return triggerHitsCount_.load(); }

private:
    bool AttachCurrentThread();
    jclass LoadClass(const char* dotName);
    bool ResolveAllMembers(const MinecraftMappings& m);
    void ClearGlobalRefs();
    bool CheckAndClearException();

    void HandlePendingManualCrystal(jobject player, jobject level, uint64_t nowMs);
    void RunTriggerBot(jobject player, jobject gameMode, jobject hitResult, uint64_t nowMs);
    void RunCrystalAutoHit(jobject player, jobject level, jobject gameMode, jobject hitResult, uint64_t nowMs);
    void RemoveCrystalEntity(jobject level, jint entityId);

    JavaVM* jvm_ = nullptr;
    JNIEnv* env_ = nullptr;
    bool initialized_ = false;
    bool initAttempted_ = false;
    MappingType mappingType_ = MappingType::None;
    std::string statusText_ = "Waiting for JVM...";

    jobject classLoader_ = nullptr;
    jmethodID midLoadClass_ = nullptr;

    // Cached global classes
    jclass clsMinecraft_ = nullptr;
    jclass clsGameMode_ = nullptr;
    jclass clsClientLevel_ = nullptr;
    jclass clsEntity_ = nullptr;
    jclass clsRemovalReason_ = nullptr;
    jclass clsLivingEntity_ = nullptr;
    jclass clsPlayer_ = nullptr;
    jclass clsEndCrystal_ = nullptr;
    jclass clsHitResult_ = nullptr;
    jclass clsHitResultType_ = nullptr;
    jclass clsEntityHitResult_ = nullptr;
    jclass clsInteractionHand_ = nullptr;

    // Cached enum globals
    jobject enumMainHand_ = nullptr;
    jobject enumHitEntity_ = nullptr;
    jobject enumRemovalKilled_ = nullptr;

    // Cached IDs
    jmethodID midMcGetInstance_ = nullptr;
    jfieldID fidMcGameMode_ = nullptr;
    jfieldID fidMcLevel_ = nullptr;
    jfieldID fidMcPlayer_ = nullptr;
    jfieldID fidMcHitResult_ = nullptr;
    jfieldID fidMcMissTime_ = nullptr;
    jfieldID fidMcScreen_ = nullptr;

    jmethodID midGmAttack_ = nullptr;
    jmethodID midClRemoveEntity_ = nullptr;

    jfieldID fidEntTickCount_ = nullptr;
    jmethodID midEntGetId_ = nullptr;
    jmethodID midEntIsAlive_ = nullptr;
    jmethodID midEntIsInvisible_ = nullptr;
    jmethodID midEntIsSpectator_ = nullptr;
    jmethodID midEntIsRemoved_ = nullptr;

    jmethodID midLivSwing_ = nullptr;
    jmethodID midLivIsUsingItem_ = nullptr;
    jmethodID midPlrGetAttackStrength_ = nullptr;

    jmethodID midHrGetType_ = nullptr;
    jmethodID midEhrGetEntity_ = nullptr;

    // Runtime state
    std::atomic<bool> inWorld_{ false };
    std::atomic<bool> leftClickFlag_{ false };
    std::atomic<int> crystalAutoHitCount_{ 0 };
    std::atomic<int> triggerHitsCount_{ 0 };

    jint pendingCrystalId_ = -1;
    jint pendingClickTick_ = 0;
    uint64_t pendingClickTimeMs_ = 0;

    uint64_t nextAllowedAttackMs_ = 0;
    uint64_t nextCrystalAutoHitMs_ = 0;
    uint64_t lastInitRetryMs_ = 0;
};

inline JvmBridge g_Jvm;

} // namespace zLegit
