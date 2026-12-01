#pragma once

namespace zLegit {

enum class MappingType {
    None = 0,
    Unobfuscated,
    Intermediary,
    OfficialObfuscated
};

struct MemberDef {
    const char* name;
    const char* sig;
};

struct MinecraftMappings {
    const char* clsMinecraft;
    const char* clsMultiPlayerGameMode;
    const char* clsClientLevel;
    const char* clsEntity;
    const char* clsEntityRemovalReason;
    const char* clsLivingEntity;
    const char* clsPlayer;
    const char* clsEndCrystal;
    const char* clsHitResult;
    const char* clsHitResultType;
    const char* clsEntityHitResult;
    const char* clsInteractionHand;

    MemberDef mcGetInstance;
    MemberDef mcGameMode;
    MemberDef mcLevel;
    MemberDef mcPlayer;
    MemberDef mcCrosshairPickEntity;
    MemberDef mcHitResult;
    MemberDef mcMissTime;
    MemberDef mcScreen;

    MemberDef gmAttack;
    MemberDef clRemoveEntity;

    MemberDef entTickCount;
    MemberDef entGetId;
    MemberDef entIsAlive;
    MemberDef entIsInvisible;
    MemberDef entIsSpectator;
    MemberDef entIsRemoved;

    MemberDef rrKilled;

    MemberDef livSwing;
    MemberDef livIsUsingItem;

    MemberDef plrGetAttackStrengthScale;

    MemberDef hrGetType;
    MemberDef hrtEntity;
    MemberDef ehrGetEntity;

    MemberDef handMainHand;
};

inline const MinecraftMappings kMappingsUnobfuscated = {
    "net.minecraft.client.Minecraft",
    "net.minecraft.client.multiplayer.MultiPlayerGameMode",
    "net.minecraft.client.multiplayer.ClientLevel",
    "net.minecraft.world.entity.Entity",
    "net.minecraft.world.entity.Entity$RemovalReason",
    "net.minecraft.world.entity.LivingEntity",
    "net.minecraft.world.entity.player.Player",
    "net.minecraft.world.entity.boss.enderdragon.EndCrystal",
    "net.minecraft.world.phys.HitResult",
    "net.minecraft.world.phys.HitResult$Type",
    "net.minecraft.world.phys.EntityHitResult",
    "net.minecraft.world.InteractionHand",

    { "getInstance", "()Lnet/minecraft/client/Minecraft;" },
    { "gameMode", "Lnet/minecraft/client/multiplayer/MultiPlayerGameMode;" },
    { "level", "Lnet/minecraft/client/multiplayer/ClientLevel;" },
    { "player", "Lnet/minecraft/client/player/LocalPlayer;" },
    { "crosshairPickEntity", "Lnet/minecraft/world/entity/Entity;" },
    { "hitResult", "Lnet/minecraft/world/phys/HitResult;" },
    { "missTime", "I" },
    { "screen", "Lnet/minecraft/client/gui/screens/Screen;" },

    { "attack", "(Lnet/minecraft/world/entity/player/Player;Lnet/minecraft/world/entity/Entity;)V" },
    { "removeEntity", "(ILnet/minecraft/world/entity/Entity$RemovalReason;)V" },

    { "tickCount", "I" },
    { "getId", "()I" },
    { "isAlive", "()Z" },
    { "isInvisible", "()Z" },
    { "isSpectator", "()Z" },
    { "isRemoved", "()Z" },

    { "KILLED", "Lnet/minecraft/world/entity/Entity$RemovalReason;" },

    { "swing", "(Lnet/minecraft/world/InteractionHand;)V" },
    { "isUsingItem", "()Z" },

    { "getAttackStrengthScale", "(F)F" },

    { "getType", "()Lnet/minecraft/world/phys/HitResult$Type;" },
    { "ENTITY", "Lnet/minecraft/world/phys/HitResult$Type;" },
    { "getEntity", "()Lnet/minecraft/world/entity/Entity;" },

    { "MAIN_HAND", "Lnet/minecraft/world/InteractionHand;" }
};

inline const MinecraftMappings kMappingsIntermediary = {
    "net.minecraft.class_310",
    "net.minecraft.class_636",
    "net.minecraft.class_638",
    "net.minecraft.class_1297",
    "net.minecraft.class_1297$class_5529",
    "net.minecraft.class_1309",
    "net.minecraft.class_1657",
    "net.minecraft.class_1511",
    "net.minecraft.class_239",
    "net.minecraft.class_239$class_240",
    "net.minecraft.class_3966",
    "net.minecraft.class_1268",

    { "method_1551", "()Lnet/minecraft/class_310;" },
    { "field_1761", "Lnet/minecraft/class_636;" },
    { "field_1687", "Lnet/minecraft/class_638;" },
    { "field_1724", "Lnet/minecraft/class_746;" },
    { "field_1692", "Lnet/minecraft/class_1297;" },
    { "field_1765", "Lnet/minecraft/class_239;" },
    { "field_1771", "I" },
    { "field_1755", "Lnet/minecraft/class_437;" },

    { "method_2918", "(Lnet/minecraft/class_1657;Lnet/minecraft/class_1297;)V" },
    { "method_2945", "(ILnet/minecraft/class_1297$class_5529;)V" },

    { "field_6012", "I" },
    { "method_5628", "()I" },
    { "method_5805", "()Z" },
    { "method_5767", "()Z" },
    { "method_7325", "()Z" },
    { "method_31481", "()Z" },

    { "field_26998", "Lnet/minecraft/class_1297$class_5529;" },

    { "method_6104", "(Lnet/minecraft/class_1268;)V" },
    { "method_6115", "()Z" },

    { "method_7261", "(F)F" },

    { "method_17783", "()Lnet/minecraft/class_239$class_240;" },
    { "field_1331", "Lnet/minecraft/class_239$class_240;" },
    { "method_17782", "()Lnet/minecraft/class_1297;" },

    { "field_5808", "Lnet/minecraft/class_1268;" }
};

inline const MinecraftMappings kMappingsOfficialObf = {
    "gfj",
    "hio",
    "hif",
    "cgk",
    "cgk$e",
    "chl",
    "ddm",
    "cyb",
    "ftk",
    "ftk$a",
    "ftj",
    "cdb",

    { "V", "()Lgfj;" },
    { "q", "Lhio;" },
    { "r", "Lhif;" },
    { "s", "Lhnh;" },
    { "t", "Lcgk;" },
    { "u", "Lftk;" },
    { "v", "I" },
    { "x", "Lgsb;" },

    { "a", "(Lddm;Lcgk;)V" },
    { "a", "(ILcgk$e;)V" },

    { "at", "I" },
    { "aA", "()I" },
    { "cb", "()Z" },
    { "cG", "()Z" },
    { "au", "()Z" },
    { "eh", "()Z" },

    { "a", "Lcgk$e;" },

    { "a", "(Lcdb;)V" },
    { "fZ", "()Z" },

    { "I", "(F)F" },

    { "d", "()Lftk$a;" },
    { "c", "Lftk$a;" },
    { "a", "()Lcgk;" },

    { "a", "Lcdb;" }
};

} // namespace zLegit
