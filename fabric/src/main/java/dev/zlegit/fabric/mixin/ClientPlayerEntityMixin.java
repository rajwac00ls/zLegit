package dev.zlegit.fabric.mixin;

import dev.zlegit.fabric.AutoCrystalModule;
import net.minecraft.client.network.ClientPlayerEntity;
import org.spongepowered.asm.mixin.Mixin;
import org.spongepowered.asm.mixin.injection.At;
import org.spongepowered.asm.mixin.injection.Inject;
import org.spongepowered.asm.mixin.injection.callback.CallbackInfo;

@Mixin(ClientPlayerEntity.class)
abstract class ClientPlayerEntityMixin {
    @Inject(method = "sendMovementPackets", at = @At("HEAD"))
    private void zlegit$beforeMovementPackets(CallbackInfo callbackInfo) {
        AutoCrystalModule.beforeMovementPackets((ClientPlayerEntity)(Object)this);
    }

    @Inject(method = "sendMovementPackets", at = @At("RETURN"))
    private void zlegit$afterMovementPackets(CallbackInfo callbackInfo) {
        AutoCrystalModule.afterMovementPackets((ClientPlayerEntity)(Object)this);
    }
}
