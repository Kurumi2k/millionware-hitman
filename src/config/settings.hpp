#pragma once
#include "core/keybind.hpp"

// Every user-facing option. A new option needs a member here and one line in ForEach().
struct Settings {
    struct Weapon {
        Toggle infiniteAmmo;
        Toggle autoPistol;
        Toggle noSpread;
        Toggle noRecoil;
    } weapon;

    struct Visuals {
        Toggle boxEsp;
        Toggle playerName;
        Toggle healthBar;
        Toggle flags;
        Toggle targetsOnly;
        bool showDowned = false;
        bool preview = false;
        int boxStyle = 0;       // full, corners, rounded
        int healthPosition = 0; // left, right, bottom
        Toggle chamsVisible;
        Toggle chamsHidden;
        Toggle chamsLocal; // paint the player's own character too
        float boxColor[4] = {1.0f, 1.0f, 1.0f, 1.0f};
        float targetColor[4] = {1.0f, 0.25f, 0.25f, 1.0f};
        float chamsVisibleColor[4] = {0.2f, 1.0f, 0.3f, 1.0f};
        float chamsHiddenColor[4] = {1.0f, 0.2f, 0.9f, 1.0f};
    } visuals;

    struct Misc {
        Toggle speedhack;
        float speed = 2.0f;
        Toggle superStealth;
        Toggle freezeBots;
        Toggle noBotAction;
    } misc;

    template <class Visitor>
    void ForEach(Visitor&& visit)
    {
        visit("weapon.infinite_ammo", weapon.infiniteAmmo);
        visit("weapon.auto_pistol", weapon.autoPistol);
        visit("weapon.no_spread", weapon.noSpread);
        visit("weapon.no_recoil", weapon.noRecoil);

        visit("visuals.box_esp", visuals.boxEsp);
        visit("visuals.player_name", visuals.playerName);
        visit("visuals.health_bar", visuals.healthBar);
        visit("visuals.flags", visuals.flags);
        visit("visuals.targets_only", visuals.targetsOnly);
        visit("visuals.show_downed", visuals.showDowned);
        visit("visuals.preview", visuals.preview);
        visit("visuals.box_style", visuals.boxStyle);
        visit("visuals.health_position", visuals.healthPosition);
        visit("visuals.chams_visible", visuals.chamsVisible);
        visit("visuals.chams_hidden", visuals.chamsHidden);
        visit("visuals.chams_local", visuals.chamsLocal);
        visit("visuals.box_color", visuals.boxColor);
        visit("visuals.target_color", visuals.targetColor);
        visit("visuals.chams_visible_color", visuals.chamsVisibleColor);
        visit("visuals.chams_hidden_color", visuals.chamsHiddenColor);

        visit("misc.speedhack", misc.speedhack);
        visit("misc.speed", misc.speed);
        visit("misc.super_stealth", misc.superStealth);
        visit("misc.freeze_bots", misc.freezeBots);
        visit("misc.no_bot_action", misc.noBotAction);
    }
};

inline Settings g_settings;
