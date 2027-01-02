#pragma once

#include <filesystem>
#include <string>
#include <string_view>

#include "exploration/exploration_system.h"

namespace qa {

inline std::filesystem::path source(std::string_view relative)
{
    return std::filesystem::u8path(VENDOR_QA_SOURCE_DIR) /
           std::filesystem::u8path(std::string(relative));
}

inline std::string source_string(std::string_view relative)
{
    return source(relative).u8string();
}

inline exploration::ItemDefinition item(
    std::string id,
    exploration::ItemCategory category = exploration::ItemCategory::Photo,
    exploration::Chapter chapter = exploration::Chapter::Memories)
{
    exploration::ItemDefinition value;
    value.id = std::move(id);
    value.name = "QA " + value.id;
    value.category = category;
    value.chapter = chapter;
    value.viewText = "text:" + value.id;
    value.pickupPrompt = "pick:" + value.id;
    return value;
}

inline exploration::InteractionCandidate candidate(
    std::string interactable,
    std::string itemId,
    float x = 0.0f,
    float y = 1.6f,
    float z = -1.0f)
{
    exploration::InteractionCandidate value;
    value.interactableId = std::move(interactable);
    value.itemId = std::move(itemId);
    value.position = {x, y, z};
    return value;
}

inline exploration::PlayerView view(
    float x = 0.0f, float y = 1.6f, float z = 0.0f,
    float fx = 0.0f, float fy = 0.0f, float fz = -1.0f)
{
    exploration::PlayerView value;
    value.position = {x, y, z};
    value.forward = {fx, fy, fz};
    return value;
}

} // namespace qa
