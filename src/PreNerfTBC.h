#ifndef __PRENERFTBC_H
#define __PRENERFTBC_H

#include "ScriptMgr.h"
#include "Creature.h"
#include "Unit.h"

class PreNerfTBCWorldScript : public WorldScript
{
public:
    PreNerfTBCWorldScript();
    void OnAfterConfigLoad(bool reload) override;
};

class PreNerfTBCCreatureScript : public AllCreatureScript
{
public:
    PreNerfTBCCreatureScript();
    void OnCreatureSelectLevel(CreatureTemplate const* /*cinfo*/, Creature* creature) override;
};

class PreNerfTBCUnitScript : public UnitScript
{
public:
    PreNerfTBCUnitScript();
    void ModifyMeleeDamage(Unit* target, Unit* attacker, uint32& damage) override;
};

#endif /* __PRENERFTBC_H */
