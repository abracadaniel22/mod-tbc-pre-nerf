#include "PreNerfTBC.h"
#include "Configuration/Config.h"
#include "Log.h"
#include "Map.h"
#include "ObjectMgr.h"

namespace
{
// TBC raid and dungeon instance map IDs (WoW 3.3.5a, src/server/game/Maps/AreaDefines.h).
// The outdoor world bosses (Doom Lord Kazzak, Doomwalker) are identified by creature entry instead,
// because they live in shared open-world maps (Blasted Lands / Terokkar Forest).
uint32 const TBCInstanceMapIds[] =
{
    532, // Karazhan
    565, // Gruul's Lair
    544, // Magtheridon's Lair
    548, // Serpentshrine Cavern
    550, // Tempest Keep (The Eye)
    534, // Battle for Mount Hyjal
    564, // Black Temple
    568, // Zul'Aman
    580, // Sunwell Plateau
    543, // Hellfire Ramparts
    542, // The Blood Furnace
    547, // The Slave Pens
    546, // The Underbog
    545, // The Steamvault
    553, // The Botanica
    554, // The Mechanar
    552, // The Arcatraz
    555, // Shadow Labyrinth
    556, // Sethekk Halls
    557, // Mana-Tombs
    558, // Auchenai Crypts
    560, // Old Hillsbrad Foothills (Escape from Durnholde)
    585  // Magister's Terrace
};

uint32 const CreatureEntryDoomLordKazzak = 18728;
uint32 const CreatureEntryDoomwalker = 17711;

float const DefaultPreNerfTBCMultiplier = 1.428571f;

bool IsTBCInstanceMap(uint32 mapId)
{
    for (uint32 mapIdEntry : TBCInstanceMapIds)
    {
        if (mapIdEntry == mapId)
        {
            return true;
        }
    }
    return false;
}

bool IsPreNerfTBCCreature(Creature const* creature)
{
    if (!creature)
    {
        return false;
    }

    uint32 entry = creature->GetEntry();
    if (entry == CreatureEntryDoomLordKazzak || entry == CreatureEntryDoomwalker)
    {
        return true;
    }

    if (!creature->GetMap())
    {
        return false;
    }

    return IsTBCInstanceMap(creature->GetMap()->GetId());
}

float ReadMultiplier(char const* optionName)
{
    float multiplier = sConfigMgr->GetOption<float>(optionName, DefaultPreNerfTBCMultiplier);
    return multiplier > 0.0f ? multiplier : 1.0f;
}

// Config is cached here (refreshed on startup and on .reload conf) so that frequently called hooks,
// such as the melee damage one, don't look it up every time.
struct PreNerfTBCConfig
{
    bool Enabled = false;
    float HealthMultiplier = 1.0f;
    float DamageMultiplier = 1.0f;
    bool Debug = false;
};

PreNerfTBCConfig Config;

void LoadPreNerfTBCConfig()
{
    Config.Enabled = sConfigMgr->GetOption<bool>("PreNerfTBC.Enable", true);
    Config.HealthMultiplier = ReadMultiplier("PreNerfTBC.HealthMultiplier");
    Config.DamageMultiplier = ReadMultiplier("PreNerfTBC.DamageMultiplier");
    Config.Debug = sConfigMgr->GetOption<bool>("PreNerfTBC.Debug", false);
}

// Remembers, per creature, the un-buffed max health values that other code may write back over ours.
struct PreNerfTBCCreatureInfo : public DataMap::Base
{
    uint32 UnbuffedMaxHealth = 0; // SelectLevel() result before the multiplier (includes Rate.Creature.*.HP)
    uint32 TemplateMaxHealth = 0; // raw CreatureBaseStats::GenerateHealth() value (what mod-autobalance resets to)
};

char const* const CreatureInfoKey = "PreNerfTBCCreatureInfo";
}

PreNerfTBCWorldScript::PreNerfTBCWorldScript()
    : WorldScript("PreNerfTBCWorldScript", { WORLDHOOK_ON_AFTER_CONFIG_LOAD })
{
}

void PreNerfTBCWorldScript::OnAfterConfigLoad(bool /*reload*/)
{
    LoadPreNerfTBCConfig();
}

PreNerfTBCCreatureScript::PreNerfTBCCreatureScript()
    : AllCreatureScript("PreNerfTBCCreatureScript")
{
}

// Called at the end of Creature::SelectLevel(), i.e. on initial spawn (UpdateEntry) and on every respawn,
// right after the core has recomputed health from creature_template, so the multiplier never compounds.
void PreNerfTBCCreatureScript::OnCreatureSelectLevel(CreatureTemplate const* /*cinfo*/, Creature* creature)
{
    if (!IsPreNerfTBCCreature(creature))
    {
        return;
    }

    if (!Config.Enabled)
    {
        creature->CustomData.Erase(CreatureInfoKey);
        return;
    }

    // SetMaxHealth() alone is not enough: Creature::UpdateMaxHealth() (called by UpdateEntry() right after
    // SelectLevel(), and by any later stat/aura recalculation) rebuilds max health from the UNIT_MOD_HEALTH
    // base value, so that is what has to carry the buff. Same approach as Creature::SelectLevel() itself.
    uint32 const originalMaxHealth = creature->GetCreateHealth();
    uint32 const newMaxHealth = std::max<uint32>(1, uint32(originalMaxHealth * Config.HealthMultiplier));

    creature->SetCreateHealth(newMaxHealth);
    creature->SetStatFlatModifier(UNIT_MOD_HEALTH, BASE_VALUE, float(newMaxHealth));
    creature->SetMaxHealth(newMaxHealth);
    creature->SetHealth(newMaxHealth);
    creature->ResetPlayerDamageReq();

    PreNerfTBCCreatureInfo* info = creature->CustomData.GetDefault<PreNerfTBCCreatureInfo>(CreatureInfoKey);
    info->UnbuffedMaxHealth = originalMaxHealth;
    info->TemplateMaxHealth = 0;
    CreatureTemplate const* cinfo = creature->GetCreatureTemplate();
    if (CreatureBaseStats const* stats = sObjectMgr->GetCreatureBaseStats(creature->GetLevel(), cinfo->unit_class))
    {
        info->TemplateMaxHealth = stats->GenerateHealth(cinfo);
    }

    if (Config.Debug)
    {
        LOG_INFO("server.loading", "Pre-Nerf TBC Debug: creature {} ({}) {} max health {} -> {}",
            creature->GetEntry(), creature->GetName(), creature->GetGUID().ToString(), originalMaxHealth, newMaxHealth);
    }
}

// Other code can overwrite UNIT_FIELD_MAXHEALTH directly, bypassing UNIT_MOD_HEALTH. Notably mod-autobalance,
// even with AutoBalance.Enable.Global = 0, resets dungeon creatures to their un-buffed template health in its
// own OnCreatureAddWorld (spawn) and OnAllCreatureUpdate (respawn, player level-up, ...) hooks. When the max
// health was put back to exactly one of the un-buffed values, re-apply the buff keeping the health percentage.
// Any other value (e.g. a boss script deliberately splitting health) is left alone.
void PreNerfTBCCreatureScript::OnAllCreatureUpdate(Creature* creature, uint32 /*diff*/)
{
    if (!Config.Enabled || !creature->IsAlive())
    {
        return;
    }

    uint32 const currentMaxHealth = creature->GetMaxHealth();
    uint32 const expectedMaxHealth = uint32(creature->GetTotalAuraModValue(UNIT_MOD_HEALTH));
    if (currentMaxHealth >= expectedMaxHealth)
    {
        return;
    }

    PreNerfTBCCreatureInfo const* info = creature->CustomData.Get<PreNerfTBCCreatureInfo>(CreatureInfoKey);
    if (!info || (currentMaxHealth != info->UnbuffedMaxHealth && currentMaxHealth != info->TemplateMaxHealth))
    {
        return;
    }

    float const healthPct = creature->GetHealthPct();
    creature->UpdateMaxHealth();
    creature->SetHealth(std::max<uint32>(1, uint32(creature->GetMaxHealth() * healthPct / 100.0f)));

    if (Config.Debug)
    {
        LOG_INFO("server.loading", "Pre-Nerf TBC Debug: creature {} ({}) {} max health was reset to {} by other code, "
            "restored to {}", creature->GetEntry(), creature->GetName(), creature->GetGUID().ToString(),
            currentMaxHealth, creature->GetMaxHealth());
    }
}

PreNerfTBCUnitScript::PreNerfTBCUnitScript()
    : UnitScript("PreNerfTBCUnitScript", true, { UNITHOOK_MODIFY_MELEE_DAMAGE })
{
}

void PreNerfTBCUnitScript::ModifyMeleeDamage(Unit* target, Unit* attacker, uint32& damage)
{
    if (!Config.Enabled)
    {
        return;
    }

    if (!attacker || !attacker->IsCreature())
    {
        return;
    }

    Creature* attackerCreature = attacker->ToCreature();
    if (!IsPreNerfTBCCreature(attackerCreature))
    {
        return;
    }

    damage = uint32(damage * Config.DamageMultiplier);
}
