#include "PreNerfTBC.h"
#include "Configuration/Config.h"
#include "Log.h"
#include "Map.h"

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

// Covers initial spawn (UpdateEntry) and on every respawn,
// right after the core has recomputed health from creature_template.
void PreNerfTBCCreatureScript::OnCreatureSelectLevel(CreatureTemplate const* /*cinfo*/, Creature* creature)
{
    if (!IsPreNerfTBCCreature(creature))
    {
        return;
    }

    if (!Config.Enabled)
    {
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

    if (Config.Debug)
    {
        LOG_INFO("server.loading", "Pre-Nerf TBC Debug: creature {} ({}) {} max health {} -> {}",
            creature->GetEntry(), creature->GetName(), creature->GetGUID().ToString(), originalMaxHealth, newMaxHealth);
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
