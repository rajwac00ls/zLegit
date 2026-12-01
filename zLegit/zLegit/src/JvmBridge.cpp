#include "pch.h"
#include "JvmBridge.hpp"
#include "Config.hpp"
#include <random>
#include <algorithm>

namespace zLegit {

namespace {
using FnGetCreatedJavaVMs = jint(JNICALL*)(JavaVM**, jsize, jsize*);

uint64_t NowMs() {
    return GetTickCount64();
}

int RandRange(int minVal, int maxVal) {
    if (maxVal <= minVal) return minVal;
    static thread_local std::mt19937 rng(static_cast<uint32_t>(GetTickCount64()));
    std::uniform_int_distribution<int> dist(minVal, maxVal);
    return dist(rng);
}

std::string DotsToSlashes(const char* s) {
    std::string out(s);
    for (char& c : out) {
        if (c == '.') c = '/';
    }
    return out;
}
} // namespace

const char* JvmBridge::GetMappingName() const {
    switch (mappingType_) {
        case MappingType::Unobfuscated: return "1.21.11 Unobfuscated (Mojmap)";
        case MappingType::Intermediary: return "1.21.11 Fabric (Intermediary)";
        case MappingType::OfficialObfuscated: return "1.21.11 Vanilla (Obfuscated)";
        default: return "Not Detected";
    }
}

bool JvmBridge::CheckAndClearException() {
    if (env_ && env_->ExceptionCheck()) {
        env_->ExceptionClear();
        return true;
    }
    return false;
}

bool JvmBridge::AttachCurrentThread() {
    if (!jvm_) {
        HMODULE hJvm = GetModuleHandleA("jvm.dll");
        if (!hJvm) {
            statusText_ = "jvm.dll not found";
            return false;
        }
        auto fn = reinterpret_cast<FnGetCreatedJavaVMs>(GetProcAddress(hJvm, "JNI_GetCreatedJavaVMs"));
        if (!fn) {
            statusText_ = "JNI_GetCreatedJavaVMs not found";
            return false;
        }
        jsize count = 0;
        if (fn(&jvm_, 1, &count) != JNI_OK || count <= 0 || !jvm_) {
            statusText_ = "No JavaVM instance found";
            return false;
        }
    }

    jint res = jvm_->GetEnv(reinterpret_cast<void**>(&env_), JNI_VERSION_1_8);
    if (res == JNI_EDETACHED) {
        res = jvm_->AttachCurrentThread(reinterpret_cast<void**>(&env_), nullptr);
    }
    if (res != JNI_OK || !env_) {
        statusText_ = "Failed to attach Render thread to JVM";
        return false;
    }
    return true;
}

jclass JvmBridge::LoadClass(const char* dotName) {
    if (!env_) return nullptr;

    jclass localCls = nullptr;
    if (classLoader_ && midLoadClass_) {
        jstring jName = env_->NewStringUTF(dotName);
        if (jName) {
            localCls = static_cast<jclass>(env_->CallObjectMethod(classLoader_, midLoadClass_, jName));
            env_->DeleteLocalRef(jName);
            if (CheckAndClearException()) {
                localCls = nullptr;
            }
        }
    }

    if (!localCls) {
        std::string slashName = DotsToSlashes(dotName);
        localCls = env_->FindClass(slashName.c_str());
        if (CheckAndClearException()) {
            localCls = nullptr;
        }
    }

    if (!localCls) return nullptr;
    jclass globalCls = static_cast<jclass>(env_->NewGlobalRef(localCls));
    env_->DeleteLocalRef(localCls);
    return globalCls;
}

bool JvmBridge::InitOnRenderThread() {
    if (initialized_) return true;

    uint64_t now = NowMs();
    if (initAttempted_ && (now - lastInitRetryMs_ < 1000)) {
        return false;
    }
    initAttempted_ = true;
    lastInitRetryMs_ = now;

    if (!AttachCurrentThread()) return false;

    if (env_->PushLocalFrame(64) != JNI_OK) return false;

    // Grab current thread's contextClassLoader (works on Fabric KnotClassLoader & Vanilla AppClassLoader)
    if (!classLoader_) {
        jclass clsThread = env_->FindClass("java/lang/Thread");
        if (clsThread) {
            jmethodID midCurThread = env_->GetStaticMethodID(clsThread, "currentThread", "()Ljava/lang/Thread;");
            jmethodID midGetCtxCl = env_->GetMethodID(clsThread, "getContextClassLoader", "()Ljava/lang/ClassLoader;");
            if (midCurThread && midGetCtxCl) {
                jobject curThread = env_->CallStaticObjectMethod(clsThread, midCurThread);
                if (curThread) {
                    jobject cl = env_->CallObjectMethod(curThread, midGetCtxCl);
                    if (cl) {
                        classLoader_ = env_->NewGlobalRef(cl);
                    }
                }
            }
        }
        CheckAndClearException();

        jclass clsClassLoader = env_->FindClass("java/lang/ClassLoader");
        if (clsClassLoader) {
            midLoadClass_ = env_->GetMethodID(clsClassLoader, "loadClass", "(Ljava/lang/String;)Ljava/lang/Class;");
        }
        CheckAndClearException();
    }

    // Auto-detect Minecraft 1.21.11 mapping environment
    const MinecraftMappings* selected = nullptr;
    if (jclass test = LoadClass(kMappingsUnobfuscated.clsMinecraft)) {
        env_->DeleteGlobalRef(test);
        mappingType_ = MappingType::Unobfuscated;
        selected = &kMappingsUnobfuscated;
    } else if (jclass test = LoadClass(kMappingsIntermediary.clsMinecraft)) {
        env_->DeleteGlobalRef(test);
        mappingType_ = MappingType::Intermediary;
        selected = &kMappingsIntermediary;
    } else if (jclass test = LoadClass(kMappingsOfficialObf.clsMinecraft)) {
        env_->DeleteGlobalRef(test);
        mappingType_ = MappingType::OfficialObfuscated;
        selected = &kMappingsOfficialObf;
    }

    if (!selected) {
        statusText_ = "Minecraft 1.21.11 classes not loaded yet...";
        env_->PopLocalFrame(nullptr);
        return false;
    }

    if (!ResolveAllMembers(*selected)) {
        ClearGlobalRefs();
        mappingType_ = MappingType::None;
        env_->PopLocalFrame(nullptr);
        return false;
    }

    env_->PopLocalFrame(nullptr);
    initialized_ = true;
    statusText_ = std::string("Attached: ") + GetMappingName();
    return true;
}

bool JvmBridge::ResolveAllMembers(const MinecraftMappings& m) {
    auto reqClass = [&](const char* name, jclass& out) -> bool {
        out = LoadClass(name);
        if (!out) {
            statusText_ = std::string("Missing class: ") + name;
            return false;
        }
        return true;
    };

    if (!reqClass(m.clsMinecraft, clsMinecraft_)) return false;
    if (!reqClass(m.clsMultiPlayerGameMode, clsGameMode_)) return false;
    if (!reqClass(m.clsClientLevel, clsClientLevel_)) return false;
    if (!reqClass(m.clsEntity, clsEntity_)) return false;
    if (!reqClass(m.clsEntityRemovalReason, clsRemovalReason_)) return false;
    if (!reqClass(m.clsLivingEntity, clsLivingEntity_)) return false;
    if (!reqClass(m.clsPlayer, clsPlayer_)) return false;
    if (!reqClass(m.clsEndCrystal, clsEndCrystal_)) return false;
    if (!reqClass(m.clsHitResult, clsHitResult_)) return false;
    if (!reqClass(m.clsHitResultType, clsHitResultType_)) return false;
    if (!reqClass(m.clsEntityHitResult, clsEntityHitResult_)) return false;
    if (!reqClass(m.clsInteractionHand, clsInteractionHand_)) return false;

    auto reqStaticMethod = [&](jclass c, const MemberDef& d, jmethodID& out) -> bool {
        out = env_->GetStaticMethodID(c, d.name, d.sig);
        if (CheckAndClearException() || !out) {
            statusText_ = std::string("Missing static method: ") + d.name;
            return false;
        }
        return true;
    };
    auto reqMethod = [&](jclass c, const MemberDef& d, jmethodID& out) -> bool {
        out = env_->GetMethodID(c, d.name, d.sig);
        if (CheckAndClearException() || !out) {
            statusText_ = std::string("Missing method: ") + d.name;
            return false;
        }
        return true;
    };
    auto reqField = [&](jclass c, const MemberDef& d, jfieldID& out) -> bool {
        out = env_->GetFieldID(c, d.name, d.sig);
        if (CheckAndClearException() || !out) {
            statusText_ = std::string("Missing field: ") + d.name;
            return false;
        }
        return true;
    };
    auto reqStaticEnum = [&](jclass c, const MemberDef& d, jobject& out) -> bool {
        jfieldID fid = env_->GetStaticFieldID(c, d.name, d.sig);
        if (CheckAndClearException() || !fid) {
            statusText_ = std::string("Missing enum field: ") + d.name;
            return false;
        }
        jobject local = env_->GetStaticObjectField(c, fid);
        if (CheckAndClearException() || !local) {
            statusText_ = std::string("Null enum value: ") + d.name;
            return false;
        }
        out = env_->NewGlobalRef(local);
        env_->DeleteLocalRef(local);
        return true;
    };

    if (!reqStaticMethod(clsMinecraft_, m.mcGetInstance, midMcGetInstance_)) return false;
    if (!reqField(clsMinecraft_, m.mcGameMode, fidMcGameMode_)) return false;
    if (!reqField(clsMinecraft_, m.mcLevel, fidMcLevel_)) return false;
    if (!reqField(clsMinecraft_, m.mcPlayer, fidMcPlayer_)) return false;
    if (!reqField(clsMinecraft_, m.mcHitResult, fidMcHitResult_)) return false;
    if (!reqField(clsMinecraft_, m.mcMissTime, fidMcMissTime_)) return false;
    if (!reqField(clsMinecraft_, m.mcScreen, fidMcScreen_)) return false;

    if (!reqMethod(clsGameMode_, m.gmAttack, midGmAttack_)) return false;
    if (!reqMethod(clsClientLevel_, m.clRemoveEntity, midClRemoveEntity_)) return false;

    if (!reqField(clsEntity_, m.entTickCount, fidEntTickCount_)) return false;
    if (!reqMethod(clsEntity_, m.entGetId, midEntGetId_)) return false;
    if (!reqMethod(clsEntity_, m.entIsAlive, midEntIsAlive_)) return false;
    if (!reqMethod(clsEntity_, m.entIsInvisible, midEntIsInvisible_)) return false;
    if (!reqMethod(clsEntity_, m.entIsSpectator, midEntIsSpectator_)) return false;
    if (!reqMethod(clsEntity_, m.entIsRemoved, midEntIsRemoved_)) return false;

    if (!reqMethod(clsLivingEntity_, m.livSwing, midLivSwing_)) return false;
    if (!reqMethod(clsLivingEntity_, m.livIsUsingItem, midLivIsUsingItem_)) return false;
    if (!reqMethod(clsPlayer_, m.plrGetAttackStrengthScale, midPlrGetAttackStrength_)) return false;

    if (!reqMethod(clsHitResult_, m.hrGetType, midHrGetType_)) return false;
    if (!reqMethod(clsEntityHitResult_, m.ehrGetEntity, midEhrGetEntity_)) return false;

    if (!reqStaticEnum(clsInteractionHand_, m.handMainHand, enumMainHand_)) return false;
    if (!reqStaticEnum(clsHitResultType_, m.hrtEntity, enumHitEntity_)) return false;
    if (!reqStaticEnum(clsRemovalReason_, m.rrKilled, enumRemovalKilled_)) return false;

    return true;
}

void JvmBridge::ClearGlobalRefs() {
    if (!env_) return;
    auto delCls = [&](jclass& c) { if (c) { env_->DeleteGlobalRef(c); c = nullptr; } };
    auto delObj = [&](jobject& o) { if (o) { env_->DeleteGlobalRef(o); o = nullptr; } };

    delObj(classLoader_);
    delObj(enumMainHand_);
    delObj(enumHitEntity_);
    delObj(enumRemovalKilled_);

    delCls(clsMinecraft_);
    delCls(clsGameMode_);
    delCls(clsClientLevel_);
    delCls(clsEntity_);
    delCls(clsRemovalReason_);
    delCls(clsLivingEntity_);
    delCls(clsPlayer_);
    delCls(clsEndCrystal_);
    delCls(clsHitResult_);
    delCls(clsHitResultType_);
    delCls(clsEntityHitResult_);
    delCls(clsInteractionHand_);
}

void JvmBridge::Shutdown() {
    ClearGlobalRefs();
    initialized_ = false;
}

void JvmBridge::NotifyLeftClick() {
    leftClickFlag_.store(true, std::memory_order_release);
}

void JvmBridge::RemoveCrystalEntity(jobject level, jint entityId) {
    if (!level || entityId < 0) return;
    env_->CallVoidMethod(level, midClRemoveEntity_, entityId, enumRemovalKilled_);
    CheckAndClearException();
}

void JvmBridge::HandlePendingManualCrystal(jobject player, jobject level, uint64_t nowMs) {
    if (pendingCrystalId_ == -1) return;

    jint currentTick = env_->GetIntField(player, fidEntTickCount_);
    if (CheckAndClearException()) {
        pendingCrystalId_ = -1;
        return;
    }

    // Safety timeout if click did not turn into a tick attack
    if (nowMs - pendingClickTimeMs_ > 250) {
        pendingCrystalId_ = -1;
        return;
    }

    // The attack is already handled by the time the render hook observes the click.
    if (currentTick > pendingClickTick_) {
        if (nowMs - pendingClickTimeMs_ >= static_cast<uint64_t>(g_Config.crystalOptimizer.removeDelayMs)) {
            RemoveCrystalEntity(level, pendingCrystalId_);
            pendingCrystalId_ = -1;
        }
    }
}

void JvmBridge::RunTriggerBot(jobject player, jobject gameMode, jobject hitResult, uint64_t nowMs) {
    const auto& cfg = g_Config.triggerBot;
    bool active = false;
    if (cfg.holdMode) {
        active = (cfg.keybind != 0) && ((GetAsyncKeyState(cfg.keybind) & 0x8000) != 0);
    } else {
        active = cfg.enabled;
    }

    if (!active || g_Config.menuOpen || !hitResult) return;

    if (cfg.ignoreUsingItem) {
        jboolean usingItem = env_->CallBooleanMethod(player, midLivIsUsingItem_);
        if (CheckAndClearException() || usingItem) return;
    }

    jobject hitType = env_->CallObjectMethod(hitResult, midHrGetType_);
    if (CheckAndClearException() || !hitType) return;
    if (!env_->IsSameObject(hitType, enumHitEntity_)) return;
    if (!env_->IsInstanceOf(hitResult, clsEntityHitResult_)) return;

    jobject target = env_->CallObjectMethod(hitResult, midEhrGetEntity_);
    if (CheckAndClearException() || !target) return;
    if (env_->IsSameObject(target, player)) return;

    jboolean alive = env_->CallBooleanMethod(target, midEntIsAlive_);
    jboolean removed = env_->CallBooleanMethod(target, midEntIsRemoved_);
    if (CheckAndClearException() || !alive || removed) return;

    if (env_->IsInstanceOf(target, clsPlayer_) != JNI_TRUE) return;

    jboolean spec = env_->CallBooleanMethod(target, midEntIsSpectator_);
    if (CheckAndClearException() || spec) return;

    if (cfg.ignoreInvisible) {
        jboolean invis = env_->CallBooleanMethod(target, midEntIsInvisible_);
        if (CheckAndClearException() || invis) return;
    }

    if (cfg.respectCooldown) {
        jfloat scale = env_->CallFloatMethod(player, midPlrGetAttackStrength_, 0.5f);
        if (CheckAndClearException()) return;
        if (scale < cfg.cooldownThreshold) return;
    }

    if (nowMs < nextAllowedAttackMs_) return;

    // Attack entity + swing hand on client render thread
    env_->CallVoidMethod(gameMode, midGmAttack_, player, target);
    if (CheckAndClearException()) return;
    env_->CallVoidMethod(player, midLivSwing_, enumMainHand_);
    CheckAndClearException();

    triggerHitsCount_.fetch_add(1, std::memory_order_relaxed);

    int lo = (std::min)(cfg.minDelayMs, cfg.maxDelayMs);
    int hi = (std::max)(cfg.minDelayMs, cfg.maxDelayMs);
    int delay = RandRange(lo, hi);
    if (cfg.respectCooldown && delay < 40) {
        delay = 40; // Avoid double-sending before cooldown ticker registers
    }
    nextAllowedAttackMs_ = nowMs + static_cast<uint64_t>(delay);
}

void JvmBridge::RunCrystalAutoHit(jobject player, jobject level, jobject gameMode, jobject hitResult, uint64_t nowMs) {
    if (!g_Config.crystalOptimizer.autoHit || g_Config.menuOpen || !hitResult ||
        nowMs < nextCrystalAutoHitMs_) {
        return;
    }

    jboolean usingItem = env_->CallBooleanMethod(player, midLivIsUsingItem_);
    if (CheckAndClearException() || usingItem) return;

    jobject hitType = env_->CallObjectMethod(hitResult, midHrGetType_);
    if (CheckAndClearException() || !hitType || !env_->IsSameObject(hitType, enumHitEntity_) ||
        !env_->IsInstanceOf(hitResult, clsEntityHitResult_)) {
        return;
    }

    jobject target = env_->CallObjectMethod(hitResult, midEhrGetEntity_);
    if (CheckAndClearException() || !target ||
        env_->IsInstanceOf(target, clsEndCrystal_) != JNI_TRUE) {
        return;
    }

    jboolean alive = env_->CallBooleanMethod(target, midEntIsAlive_);
    jboolean removed = env_->CallBooleanMethod(target, midEntIsRemoved_);
    if (CheckAndClearException() || !alive || removed) return;

    jint targetId = env_->CallIntMethod(target, midEntGetId_);
    if (CheckAndClearException()) return;

    env_->CallVoidMethod(gameMode, midGmAttack_, player, target);
    if (CheckAndClearException()) return;

    nextCrystalAutoHitMs_ = nowMs + static_cast<uint64_t>(RandRange(30, 50));
    crystalAutoHitCount_.fetch_add(1, std::memory_order_relaxed);

    env_->CallVoidMethod(player, midLivSwing_, enumMainHand_);
    CheckAndClearException();

    if (g_Config.crystalOptimizer.enabled && targetId >= 0) {
        if (g_Config.crystalOptimizer.removeDelayMs <= 0) {
            RemoveCrystalEntity(level, targetId);
        } else {
            pendingCrystalId_ = targetId;
            pendingClickTick_ = env_->GetIntField(player, fidEntTickCount_) - 1;
            if (CheckAndClearException()) {
                pendingCrystalId_ = -1;
                return;
            }
            pendingClickTimeMs_ = nowMs;
        }
    }
}

void JvmBridge::TickOnRenderThread(bool windowFocused) {
    if (!initialized_) {
        if (!InitOnRenderThread()) return;
    }

    if (env_->PushLocalFrame(32) != JNI_OK) return;

    jobject mc = env_->CallStaticObjectMethod(clsMinecraft_, midMcGetInstance_);
    if (CheckAndClearException() || !mc) {
        inWorld_.store(false);
        env_->PopLocalFrame(nullptr);
        return;
    }

    jobject player = env_->GetObjectField(mc, fidMcPlayer_);
    jobject level = env_->GetObjectField(mc, fidMcLevel_);
    jobject gameMode = env_->GetObjectField(mc, fidMcGameMode_);
    jobject screen = env_->GetObjectField(mc, fidMcScreen_);
    jobject hitResult = env_->GetObjectField(mc, fidMcHitResult_);
    if (CheckAndClearException() || !player || !level || !gameMode) {
        inWorld_.store(false);
        pendingCrystalId_ = -1;
        leftClickFlag_.store(false);
        env_->PopLocalFrame(nullptr);
        return;
    }

    inWorld_.store(true);
    uint64_t nowMs = NowMs();

    // Consume manual left click for Crystal Optimizer
    if (leftClickFlag_.exchange(false, std::memory_order_acq_rel) && windowFocused) {
        if (g_Config.crystalOptimizer.enabled && !g_Config.menuOpen && !screen && hitResult) {
            jint missTime = env_->GetIntField(mc, fidMcMissTime_);
            if (!CheckAndClearException() && missTime <= 0) {
                jobject hitType = env_->CallObjectMethod(hitResult, midHrGetType_);
                if (!CheckAndClearException() && hitType && env_->IsSameObject(hitType, enumHitEntity_) &&
                    env_->IsInstanceOf(hitResult, clsEntityHitResult_)) {
                    jobject target = env_->CallObjectMethod(hitResult, midEhrGetEntity_);
                    if (!CheckAndClearException() && target && env_->IsInstanceOf(target, clsEndCrystal_)) {
                        jint cid = env_->CallIntMethod(target, midEntGetId_);
                        jint curTick = env_->GetIntField(player, fidEntTickCount_);
                        if (!CheckAndClearException() && cid >= 0) {
                            pendingCrystalId_ = cid;
                            pendingClickTick_ = curTick - 1;
                            pendingClickTimeMs_ = nowMs;
                        }
                    }
                }
            }
        }
    }

    if (g_Config.crystalOptimizer.enabled) {
        HandlePendingManualCrystal(player, level, nowMs);
    } else {
        pendingCrystalId_ = -1;
    }

    if (!screen && windowFocused) {
        RunTriggerBot(player, gameMode, hitResult, nowMs);
        RunCrystalAutoHit(player, level, gameMode, hitResult, nowMs);
    }

    env_->PopLocalFrame(nullptr);
}

} // namespace zLegit
