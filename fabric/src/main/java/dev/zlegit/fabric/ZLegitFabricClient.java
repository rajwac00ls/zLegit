package dev.zlegit.fabric;

import net.fabricmc.api.ClientModInitializer;
import net.fabricmc.fabric.api.client.event.lifecycle.v1.ClientTickEvents;

public final class ZLegitFabricClient implements ClientModInitializer {
    @Override
    public void onInitializeClient() {
        AutoCrystalModule module = new AutoCrystalModule();
        module.initialize();
        ClientTickEvents.END_CLIENT_TICK.register(module::tick);
    }
}
