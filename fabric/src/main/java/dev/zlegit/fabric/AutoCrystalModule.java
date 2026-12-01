package dev.zlegit.fabric;

import java.io.IOException;
import java.io.Reader;
import java.io.Writer;
import java.nio.file.Files;
import java.nio.file.Path;
import java.util.List;
import java.util.Properties;
import java.util.concurrent.ThreadLocalRandom;
import net.fabricmc.loader.api.FabricLoader;
import net.minecraft.block.Blocks;
import net.minecraft.client.MinecraftClient;
import net.minecraft.client.network.ClientPlayerEntity;
import net.minecraft.entity.Entity;
import net.minecraft.entity.ItemEntity;
import net.minecraft.entity.decoration.EndCrystalEntity;
import net.minecraft.entity.mob.MagmaCubeEntity;
import net.minecraft.entity.mob.SlimeEntity;
import net.minecraft.entity.player.PlayerEntity;
import net.minecraft.item.Item;
import net.minecraft.item.Items;
import net.minecraft.util.ActionResult;
import net.minecraft.util.Hand;
import net.minecraft.util.hit.BlockHitResult;
import net.minecraft.util.hit.EntityHitResult;
import net.minecraft.util.hit.HitResult;
import net.minecraft.util.math.BlockPos;
import net.minecraft.util.math.Box;
import net.minecraft.util.math.MathHelper;
import net.minecraft.util.math.Vec3d;
import net.minecraft.world.RaycastContext;
import org.slf4j.Logger;
import org.slf4j.LoggerFactory;
import org.lwjgl.glfw.GLFW;

public final class AutoCrystalModule {
    private static final Logger LOGGER = LoggerFactory.getLogger("zlegit-autocrystal");
    private static final int TOGGLE_KEY = GLFW.GLFW_KEY_F6;
    private static AutoCrystalModule instance;

    private final MinecraftClient client = MinecraftClient.getInstance();
    private final Settings settings = new Settings();

    private boolean enabled;
    private boolean toggleKeyDown;
    private boolean pendingDisable;
    private int pendingDisableTicks;
    private long nextActionAt;
    private BlockPos lastPlacePos;
    private double lastCrystalDamage;
    private Entity outlinedEntity;
    private boolean outlinedEntityWasGlowing;
    private Entity pendingHeadBobTarget;
    private float pendingHeadBobPitch;
    private float restorePitch;
    private boolean headBobApplied;

    void initialize() {
        instance = this;
        settings.load();
    }

    void tick(MinecraftClient minecraft) {
        boolean pressed = GLFW.glfwGetKey(minecraft.getWindow().getHandle(), TOGGLE_KEY) == GLFW.GLFW_PRESS;
        if (pressed && !toggleKeyDown && minecraft.isWindowFocused()) {
            toggle();
        }
        toggleKeyDown = pressed;

        if (minecraft.player == null || minecraft.world == null) {
            pendingHeadBobTarget = null;
            clearOutline();
            return;
        }

        if (pendingDisable) {
            finishPendingDisable();
            return;
        }
        if (!enabled || minecraft.currentScreen != null || !minecraft.isWindowFocused()) {
            clearOutline();
            return;
        }

        ClientPlayerEntity player = minecraft.player;
        if (player.isUsingItem() || (!settings.inAir && !player.isOnGround())) {
            clearOutline();
            return;
        }

        long now = System.currentTimeMillis();
        if (now < nextActionAt) {
            updateOutline(crosshairEntity());
            return;
        }

        nextActionAt = now + settings.nextDelay();
        Entity crosshairEntity = crosshairEntity();
        updateOutline(crosshairEntity);

        if (crosshairEntity != null) {
            if (settings.pauseOnKill && isLootNearby(crosshairEntity.getBlockPos())) {
                return;
            }
            Vec3d crystalPos = entityPosition(crosshairEntity);
            if (!passesDamageTick(crystalPos)) {
                return;
            }
            attack(crosshairEntity);
            lastCrystalDamage = estimateDamage(crystalPos);
            lastPlacePos = null;
            return;
        }

        if (!(minecraft.crosshairTarget instanceof BlockHitResult blockHit)) {
            return;
        }

        BlockPos basePos = blockHit.getBlockPos();
        if (!isCrystalBase(basePos)) {
            return;
        }

        if (settings.headBob) {
            Entity nearbyCrystal = findCrystalAbove(basePos);
            if (nearbyCrystal != null && targetWithHeadBob(nearbyCrystal)) {
                if (settings.pauseOnKill && isLootNearby(nearbyCrystal.getBlockPos())) {
                    return;
                }
                Vec3d crystalPos = entityPosition(nearbyCrystal);
                if (passesDamageTick(crystalPos)) {
                    pendingHeadBobTarget = nearbyCrystal;
                    lastCrystalDamage = estimateDamage(crystalPos);
                    lastPlacePos = null;
                    return;
                }
            }
        }

        if (!canPlaceAt(basePos)) {
            return;
        }

        if (!selectCrystalIfNeeded()) {
            return;
        }

        ActionResult result = minecraft.interactionManager.interactBlock(player, Hand.MAIN_HAND, blockHit);
        if (result.isAccepted()) {
            player.swingHand(Hand.MAIN_HAND);
            lastPlacePos = basePos.toImmutable();
            lastCrystalDamage = estimateDamage(basePos.up().toCenterPos());
        }
    }

    public static void beforeMovementPackets(ClientPlayerEntity player) {
        AutoCrystalModule module = instance;
        if (module == null || module.pendingHeadBobTarget == null || !module.enabled) {
            return;
        }

        module.restorePitch = player.getPitch();
        player.setPitch(module.pendingHeadBobPitch);
        module.headBobApplied = true;
    }

    public static void afterMovementPackets(ClientPlayerEntity player) {
        AutoCrystalModule module = instance;
        if (module == null || !module.headBobApplied) {
            return;
        }

        player.setPitch(module.restorePitch);
        module.headBobApplied = false;
        Entity target = module.pendingHeadBobTarget;
        module.pendingHeadBobTarget = null;
        if (target != null && module.client.world != null && target.isAlive() &&
            module.client.world.getEntityById(target.getId()) == target) {
            module.attack(target);
        }
    }

    private void toggle() {
        if (enabled && settings.alwaysBreakLast && crosshairEntity() != null) {
            pendingDisable = true;
            pendingDisableTicks = 0;
            return;
        }

        enabled = !enabled;
        pendingDisable = false;
        if (!enabled) {
            clearOutline();
            pendingHeadBobTarget = null;
            lastPlacePos = null;
        }
        notify(enabled ? "AutoCrystal enabled" : "AutoCrystal disabled");
    }

    private void finishPendingDisable() {
        Entity target = crosshairEntity();
        if (target == null || ++pendingDisableTicks > 20) {
            pendingDisable = false;
            enabled = false;
            clearOutline();
            notify("AutoCrystal disabled");
            return;
        }

        if (client.currentScreen != null || !client.isWindowFocused() ||
            client.player.isUsingItem() || System.currentTimeMillis() < nextActionAt) {
            return;
        }

        nextActionAt = System.currentTimeMillis() + settings.nextDelay();
        attack(target);
        lastPlacePos = null;
        updateOutline(target);
    }

    private Entity crosshairEntity() {
        if (!(client.crosshairTarget instanceof EntityHitResult hit)) {
            return null;
        }
        Entity entity = hit.getEntity();
        if (!(entity instanceof EndCrystalEntity) && !(entity instanceof SlimeEntity) &&
            !(entity instanceof MagmaCubeEntity)) {
            return null;
        }
        return entity.isAlive() ? entity : null;
    }

    private boolean selectCrystalIfNeeded() {
        if (client.player.getMainHandStack().isOf(Items.END_CRYSTAL)) {
            return true;
        }
        if (!settings.autoSwitch) {
            return false;
        }

        for (int slot = 0; slot < 9; slot++) {
            if (client.player.getInventory().getStack(slot).isOf(Items.END_CRYSTAL)) {
                client.player.getInventory().setSelectedSlot(slot);
                nextActionAt = System.currentTimeMillis() + settings.nextDelay();
                return false;
            }
        }
        return false;
    }

    private boolean isCrystalBase(BlockPos pos) {
        return client.world.getBlockState(pos).isOf(Blocks.OBSIDIAN) ||
            client.world.getBlockState(pos).isOf(Blocks.BEDROCK);
    }

    private boolean canPlaceAt(BlockPos basePos) {
        BlockPos airPos = basePos.up();
        if (!client.world.isAir(airPos) || !client.world.isAir(airPos.up())) {
            return false;
        }
        Box volume = new Box(airPos).stretch(0.0, 1.0, 0.0);
        return client.world.getOtherEntities(null, volume, entity -> !(entity instanceof ItemEntity)).isEmpty();
    }

    private void attack(Entity target) {
        client.interactionManager.attackEntity(client.player, target);
        client.player.swingHand(Hand.MAIN_HAND);
    }

    private Entity findCrystalAbove(BlockPos basePos) {
        Box search = new Box(basePos.up()).expand(0.25);
        List<EndCrystalEntity> crystals = client.world.getEntitiesByClass(
            EndCrystalEntity.class, search, EndCrystalEntity::isAlive
        );
        Vec3d center = basePos.up().toCenterPos();
        return crystals.stream()
            .filter(crystal -> entityPosition(crystal).squaredDistanceTo(center) < 1.0)
            .min((left, right) -> Double.compare(
                left.squaredDistanceTo(client.player.getEyePos()),
                right.squaredDistanceTo(client.player.getEyePos())
            ))
            .orElse(null);
    }

    private boolean targetWithHeadBob(Entity target) {
        Vec3d eye = client.player.getEyePos();
        Box box = target.getBoundingBox().expand(0.1);
        Vec3d aim = box.getCenter();
        double dx = aim.x - eye.x;
        double dy = aim.y - eye.y;
        double dz = aim.z - eye.z;
        float pitch = (float)-Math.toDegrees(Math.atan2(dy, Math.sqrt(dx * dx + dz * dz)));
        pitch = MathHelper.clamp(pitch, -89.9f, 89.9f);

        Vec3d direction = Vec3d.fromPolar(pitch, client.player.getYaw()).multiply(3.0);
        java.util.Optional<Vec3d> hitPoint = box.raycast(eye, eye.add(direction));
        if (hitPoint.isEmpty() || eye.distanceTo(hitPoint.get()) > 2.9) {
            return false;
        }

        pendingHeadBobPitch = pitch;
        return true;
    }

    private boolean passesDamageTick(Vec3d crystalPos) {
        if (!settings.damageTick) {
            return true;
        }
        PlayerEntity target = closestTarget();
        if (target == null) {
            return true;
        }
        if (target.hurtTime == 0) {
            lastCrystalDamage = 0.0;
        }
        return estimateDamage(target, crystalPos) >= lastCrystalDamage;
    }

    private double estimateDamage(Vec3d crystalPos) {
        PlayerEntity target = closestTarget();
        return target == null ? 0.0 : estimateDamage(target, crystalPos);
    }

    private double estimateDamage(PlayerEntity target, Vec3d crystalPos) {
        double distance = Math.sqrt(entityPosition(target).squaredDistanceTo(crystalPos));
        if (distance > 12.0 || target.isCreative() || target.isSpectator()) {
            return 0.0;
        }

        double impact = 1.0 - distance / 12.0;
        Vec3d eye = target.getEyePos();
        HitResult obstruction = client.world.raycast(new RaycastContext(
            crystalPos, eye, RaycastContext.ShapeType.COLLIDER,
            RaycastContext.FluidHandling.NONE, target
        ));
        double exposure = obstruction.getType() == HitResult.Type.MISS ? 1.0 : 0.0;
        impact *= exposure;
        return (impact * impact + impact) * 42.0 + 1.0;
    }

    private PlayerEntity closestTarget() {
        PlayerEntity closest = null;
        double closestDistance = 12.0 * 12.0;
        for (PlayerEntity candidate : client.world.getPlayers()) {
            if (candidate == client.player || !candidate.isAlive() ||
                candidate.isSpectator() || candidate.isCreative()) {
                continue;
            }
            double distance = candidate.squaredDistanceTo(client.player);
            if (distance < closestDistance) {
                closest = candidate;
                closestDistance = distance;
            }
        }
        return closest;
    }

    private static Vec3d entityPosition(Entity entity) {
        return new Vec3d(entity.getX(), entity.getY(), entity.getZ());
    }

    private boolean isLootNearby(BlockPos pos) {
        Box box = new Box(pos).expand(15.0);
        int valuableLoot = 0;
        for (ItemEntity itemEntity : client.world.getEntitiesByClass(ItemEntity.class, box, Entity::isAlive)) {
            if (itemEntity.getY() >= pos.getY() && isValuableLoot(itemEntity.getStack().getItem())) {
                valuableLoot++;
                if (valuableLoot > 3) {
                    return true;
                }
            }
        }
        return false;
    }

    private boolean isValuableLoot(Item item) {
        return item == Items.DIAMOND_HELMET || item == Items.DIAMOND_CHESTPLATE ||
            item == Items.DIAMOND_LEGGINGS || item == Items.DIAMOND_BOOTS ||
            item == Items.NETHERITE_HELMET || item == Items.NETHERITE_CHESTPLATE ||
            item == Items.NETHERITE_LEGGINGS || item == Items.NETHERITE_BOOTS ||
            item == Items.DIAMOND_PICKAXE || item == Items.NETHERITE_PICKAXE ||
            item == Items.DIAMOND_SWORD || item == Items.NETHERITE_SWORD ||
            item == Items.DIAMOND_AXE || item == Items.NETHERITE_AXE ||
            item == Items.TOTEM_OF_UNDYING || item == Items.GOLDEN_APPLE ||
            item == Items.ENCHANTED_GOLDEN_APPLE || item == Items.ENDER_PEARL ||
            item == Items.EXPERIENCE_BOTTLE || item == Items.END_CRYSTAL ||
            item == Items.RESPAWN_ANCHOR || item == Items.GLOWSTONE;
    }

    private void updateOutline(Entity entity) {
        if (outlinedEntity == entity) {
            return;
        }
        clearOutline();
        if (settings.render && entity != null) {
            outlinedEntity = entity;
            outlinedEntityWasGlowing = entity.isGlowing();
            entity.setGlowing(true);
        }
    }

    private void clearOutline() {
        if (outlinedEntity != null && !outlinedEntityWasGlowing) {
            outlinedEntity.setGlowing(false);
        }
        outlinedEntity = null;
    }

    private void notify(String message) {
        if (client.player != null) {
            client.player.sendMessage(net.minecraft.text.Text.literal("[zLegit] " + message), true);
        }
    }

    private static final class Settings {
        private final Path path = FabricLoader.getInstance().getConfigDir().resolve("zlegit-autocrystal.properties");
        private int delayMin = 30;
        private int delayMax = 130;
        private boolean inAir;
        private boolean damageTick;
        private boolean pauseOnKill;
        private boolean autoSwitch;
        private boolean headBob;
        private boolean render = true;
        private boolean alwaysBreakLast = true;

        private void load() {
            Properties properties = new Properties();
            if (Files.exists(path)) {
                try (Reader reader = Files.newBufferedReader(path)) {
                    properties.load(reader);
                } catch (IOException exception) {
                    LOGGER.error("Could not read AutoCrystal settings from {}", path, exception);
                }
            }
            delayMin = readInt(properties, "delayMin", delayMin, 0, 200);
            delayMax = readInt(properties, "delayMax", delayMax, 0, 200);
            inAir = Boolean.parseBoolean(properties.getProperty("inAir", Boolean.toString(inAir)));
            damageTick = Boolean.parseBoolean(properties.getProperty("damageTick", Boolean.toString(damageTick)));
            pauseOnKill = Boolean.parseBoolean(properties.getProperty("pauseOnKill", Boolean.toString(pauseOnKill)));
            autoSwitch = Boolean.parseBoolean(properties.getProperty("autoSwitch", Boolean.toString(autoSwitch)));
            headBob = Boolean.parseBoolean(properties.getProperty("headBob", Boolean.toString(headBob)));
            render = Boolean.parseBoolean(properties.getProperty("render", Boolean.toString(render)));
            alwaysBreakLast = Boolean.parseBoolean(properties.getProperty("alwaysBreakLast", Boolean.toString(alwaysBreakLast)));
            save(properties);
        }

        private int readInt(Properties properties, String key, int fallback, int min, int max) {
            try {
                return MathHelper.clamp(Integer.parseInt(properties.getProperty(key, Integer.toString(fallback))), min, max);
            } catch (NumberFormatException exception) {
                LOGGER.warn("Invalid AutoCrystal setting {} in {}; using {}", key, path, fallback);
                return fallback;
            }
        }

        private long nextDelay() {
            int low = Math.min(delayMin, delayMax);
            int high = Math.max(delayMin, delayMax);
            return ThreadLocalRandom.current().nextLong(low, (long)high + 1L);
        }

        private void save(Properties properties) {
            properties.setProperty("delayMin", Integer.toString(delayMin));
            properties.setProperty("delayMax", Integer.toString(delayMax));
            properties.setProperty("inAir", Boolean.toString(inAir));
            properties.setProperty("damageTick", Boolean.toString(damageTick));
            properties.setProperty("pauseOnKill", Boolean.toString(pauseOnKill));
            properties.setProperty("autoSwitch", Boolean.toString(autoSwitch));
            properties.setProperty("headBob", Boolean.toString(headBob));
            properties.setProperty("render", Boolean.toString(render));
            properties.setProperty("alwaysBreakLast", Boolean.toString(alwaysBreakLast));
            try {
                Files.createDirectories(path.getParent());
                try (Writer writer = Files.newBufferedWriter(path)) {
                    properties.store(writer, "zLegit AutoCrystal settings (LOL V2 reference)");
                }
            } catch (IOException exception) {
                LOGGER.error("Could not write AutoCrystal settings to {}", path, exception);
            }
        }
    }
}
