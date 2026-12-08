#pragma once

// Every user-facing option. A new option needs a member here and one line in ForEach().
struct Settings {
    struct Weapon {
        bool infiniteAmmo = false;
        bool autoPistol = false;
        bool noSpread = false;
        bool noRecoil = false;
    } weapon;

    struct Visuals {
        bool boxEsp = false;
        bool healthBar = false;
        bool flags = false;
        bool targetsOnly = false;
        bool showDowned = false;
        bool chamsVisible = false;
        bool chamsHidden = false;
        float boxColor[4] = {1.0f, 1.0f, 1.0f, 1.0f};
        float targetColor[4] = {1.0f, 0.25f, 0.25f, 1.0f};
        float chamsVisibleColor[4] = {0.2f, 1.0f, 0.3f, 1.0f};
        float chamsHiddenColor[4] = {1.0f, 0.2f, 0.9f, 1.0f};
        bool preview = false;
    } visuals;

    struct Misc {
        bool airwalk = false;
        bool speedhack = false;
        float speed = 2.0f;
        bool superStealth = false;
        bool freezeBots = false;
        bool noBotAction = false;
    } misc;

    template <class Visitor>
    void ForEach(Visitor&& visit)
    {
        visit("weapon.infinite_ammo", weapon.infiniteAmmo);
        visit("weapon.auto_pistol", weapon.autoPistol);
        visit("weapon.no_spread", weapon.noSpread);
        visit("weapon.no_recoil", weapon.noRecoil);

        visit("visuals.box_esp", visuals.boxEsp);
        visit("visuals.health_bar", visuals.healthBar);
        visit("visuals.flags", visuals.flags);
        visit("visuals.targets_only", visuals.targetsOnly);
        visit("visuals.show_downed", visuals.showDowned);
        visit("visuals.chams_visible", visuals.chamsVisible);
        visit("visuals.chams_hidden", visuals.chamsHidden);
        visit("visuals.box_color", visuals.boxColor);
        visit("visuals.target_color", visuals.targetColor);
        visit("visuals.chams_visible_color", visuals.chamsVisibleColor);
        visit("visuals.chams_hidden_color", visuals.chamsHiddenColor);
        visit("visuals.preview", visuals.preview);

        visit("misc.airwalk", misc.airwalk);
        visit("misc.speedhack", misc.speedhack);
        visit("misc.speed", misc.speed);
        visit("misc.super_stealth", misc.superStealth);
        visit("misc.freeze_bots", misc.freezeBots);
        visit("misc.no_bot_action", misc.noBotAction);
    }
};

inline Settings g_settings;
