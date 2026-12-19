#include "PreNerfTBC.h"
#include "Configuration/Config.h"

// Loader function name is derived from the module directory name:
// modules/mod-tbc-pre-nerf  ->  Addmod_tbc_pre_nerfScripts()
void Addmod_tbc_pre_nerfScripts()
{
    bool const enabled = sConfigMgr->GetOption<bool>("PreNerfTBC.Enable", true);

    LOG_INFO("server.loading", "Pre-Nerf TBC {}", enabled ? "ENABLED" : "DISABLED");

    new PreNerfTBCWorldScript();    // caches the config on startup and on .reload conf
    new PreNerfTBCCreatureScript(); // OnCreatureSelectLevel (health restore on spawn + respawn)
                                    // OnAllCreatureUpdate (re-applies it if mod-autobalance resets max health)
    new PreNerfTBCUnitScript();     // registers UNITHOOK_MODIFY_MELEE_DAMAGE (damage restore)
}
