#include "LeavingSkin.h"
#include "../files/OwnSkins.h"
#include "../files/SongDesk.h"
#include "../look/Skins.h"

namespace iconsequence {

void beforeLeavingSkin(AppContext& context, std::function<void()> then)
{
    const auto chosen = look::chosenOwnSkin(context.settings);
    if (!chosen || !context.ownSkins.wouldLose(chosen->skin))
        return then();
    const auto save = [then, skin = *chosen, &ownSkins = context.ownSkins] {
        ownSkins.save(skin, [then](const look::OwnSkinWithFile&) { then(); });
    };
    context.desk.ask(questions::saveChanges(chosen->skin.name), {save, then, [] {}});
}

} // namespace iconsequence
