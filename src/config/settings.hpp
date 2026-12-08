#pragma once
#include "core/keybind.hpp"

// Every user-facing option. A new option needs a member here and one line in ForEach().
struct Settings {
    struct Weapon {
        bool infiniteAmmo = false;
        Toggle autoPistol;
        bool noSpread = false;
        bool noRecoil = false;
        bool piercing = false; // the player's bullets pass through everything
    } weapon;

    struct Visuals {
        // Turns everything on the Visuals tab on or off. Right click its key to choose toggle or hold.
        Toggle master{true, 0, Toggle::kAlways};
        bool boxEsp = false;
        bool playerName = false;
        bool healthBar = false;
        bool flags = false;
        bool targetsOnly = false;
        bool showDowned = false;
        int boxStyle = 0;       // full, corners, rounded
        int healthPosition = 0; // left, right, bottom
        bool chamsVisible = false;
        bool chamsHidden = false;
        bool chamsLocal = false; // the player's own character
        float boxColor[4] = {1.0f, 1.0f, 1.0f, 1.0f};
        float targetColor[4] = {1.0f, 0.25f, 0.25f, 1.0f};
        float chamsVisibleColor[4] = {0.2f, 1.0f, 0.3f, 1.0f};
        float chamsHiddenColor[4] = {1.0f, 0.2f, 0.9f, 1.0f};
        float chamsLocalColor[4] = {0.2f, 0.6f, 1.0f, 1.0f};

        bool EspOn() const { return master.IsOn() && (boxEsp || playerName || healthBar || flags); }
        bool ChamsOn() const { return master.IsOn() && (chamsVisible || chamsHidden || chamsLocal); }
    } visuals;

    struct Misc {
        Toggle speedhack;
        float speed = 2.0f;
        Toggle superStealth;
        bool freezeBots = false;
        bool noBotAction = false;
    } misc;

    struct Menu {
        float accent[4] = {0.0f, 0.898f, 0.933f, 1.0f}; // watermark, tabs, logo and controls
    } menu;
    template <class Visitor>
    void ForEach(Visitor&& visit)
    {
        visit("weapon.infinite_ammo", weapon.infiniteAmmo);
        visit("weapon.auto_pistol", weapon.autoPistol);
        visit("weapon.no_spread", weapon.noSpread);
        visit("weapon.no_recoil", weapon.noRecoil);
        visit("weapon.piercing", weapon.piercing);

        visit("visuals.master", visuals.master);
        visit("visuals.box_esp", visuals.boxEsp);
        visit("visuals.player_name", visuals.playerName);
        visit("visuals.health_bar", visuals.healthBar);
        visit("visuals.flags", visuals.flags);
        visit("visuals.targets_only", visuals.targetsOnly);
        visit("visuals.show_downed", visuals.showDowned);
        visit("visuals.box_style", visuals.boxStyle);
        visit("visuals.health_position", visuals.healthPosition);
        visit("visuals.chams_visible", visuals.chamsVisible);
        visit("visuals.chams_hidden", visuals.chamsHidden);
        visit("visuals.chams_local", visuals.chamsLocal);
        visit("visuals.box_color", visuals.boxColor);
        visit("visuals.target_color", visuals.targetColor);
        visit("visuals.chams_visible_color", visuals.chamsVisibleColor);
        visit("visuals.chams_hidden_color", visuals.chamsHiddenColor);
        visit("visuals.chams_local_color", visuals.chamsLocalColor);

        visit("misc.speedhack", misc.speedhack);
        visit("misc.speed", misc.speed);
        visit("misc.super_stealth", misc.superStealth);
        visit("misc.freeze_bots", misc.freezeBots);
        visit("misc.no_bot_action", misc.noBotAction);

        visit("menu.accent", menu.accent);
    }
};

inline Settings g_settings;
