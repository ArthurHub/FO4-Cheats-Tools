#include "GameSettings.h"

#include "core/game/GameUtils.h"

namespace cheats_tools::game
{
    /**
     * A game setting, else an INI setting, by its name ("fJumpHeightMin", "bForceGodMode:VR"); null where the game has
     * neither.
     */
    RE::Setting* findSetting(const char* name)
    {
        if (const auto collection = RE::GameSettingCollection::GetSingleton()) {
            if (const auto setting = collection->GetSetting(name)) {
                return setting;
            }
        }
        return f4cf::game::getIniSetting(name);
    }

    /**
     * A float setting's value now, 0 where the game has none.
     */
    float floatSetting(const char* name)
    {
        const auto setting = findSetting(name);
        return setting && setting->GetType() == RE::Setting::SETTING_TYPE::kFloat ? setting->GetFloat() : 0.0f;
    }

    /**
     * An int setting's value by its name; none where there is no setting of that name and type.
     */
    std::optional<int> intSetting(const char* name)
    {
        const auto setting = findSetting(name);
        if (!setting || setting->GetType() != RE::Setting::SETTING_TYPE::kInt) {
            return std::nullopt;
        }
        return setting->GetInt();
    }

    /**
     * The held settings' way into the game: float and binary settings, read and written in place.
     */
    actions::SettingAccess settingAccess()
    {
        return { .read = [](const std::string& name) -> std::optional<actions::SettingValue> {
                    const auto setting = findSetting(name.c_str());
                    if (!setting) {
                        logger::warn("Settings: no setting {}", name);
                        return std::nullopt;
                    }
                    switch (setting->GetType()) {
                    case RE::Setting::SETTING_TYPE::kFloat:
                        return setting->GetFloat();
                    case RE::Setting::SETTING_TYPE::kBinary:
                        return setting->GetBinary();
                    default:
                        logger::warn("Settings: {} is neither a float nor a binary setting", name);
                        return std::nullopt;
                    }
                },
            .write =
                [](const std::string& name, const actions::SettingValue& value) {
                    const auto setting = findSetting(name.c_str());
                    if (!setting) {
                        return;
                    }
                    if (const auto f = std::get_if<float>(&value)) {
                        setting->SetFloat(*f);
                        logger::info("Settings: {} set to {}", name, *f);
                    } else {
                        setting->SetBinary(std::get<bool>(value));
                        logger::info("Settings: {} set to {}", name, std::get<bool>(value));
                    }
                } };
    }
}
