#include <TiltedOnlinePCH.h>

#include <Services/QuestService.h>

struct ModManager;

// Whether any mods are loaded, or were when the game was saved. The game gives no achievements then, and this mod comes
// with plugins of its own. Same approach as SSE Engine Fixes (EnableAchievementsWithMods).
TP_THIS_FUNCTION(THasMods, bool, ModManager, bool aCheckPlayer);
static THasMods* RealHasMods = nullptr;

static bool TP_MAKE_THISCALL(HookHasMods, ModManager, bool aCheckPlayer)
{
    // Catching up with a friend runs the stages that give achievements, but those are for playing them
    return QuestService::IsCatchingUp();
}

static TiltedPhoques::Initializer s_achievementHooks(
    []()
    {
        POINTER_SKYRIMSE(THasMods, s_hasMods, 441528);

        RealHasMods = s_hasMods.Get();

        TP_HOOK(&RealHasMods, HookHasMods);
    });
