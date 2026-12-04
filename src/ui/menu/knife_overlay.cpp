#include <stdafx.hpp>

#include <features/chams/preview.hpp>
#include <features/chams/renderer.hpp>
#include <ui/menu/knife_overlay.hpp>
#include <ui/menu/internal.hpp>
#include <ui/overlay/overlay.hpp>
#include <imgui.h>

#include <algorithm>
#include <cstdint>
#include <string>
#include <vector>

namespace ui
{
using namespace ui::menu::detail;

namespace
{
struct knife_overlay_settings
{
    bool enabled{};
    bool inspect{};
    float scale{0.72f};
    float right_offset{28.0f};
    float bottom_offset{24.0f};
    int selected_model{};
    bool models_scanned{};
    std::vector<std::string> models{};
};

knife_overlay_settings g_settings{};

void scan_knife_models()
{
    auto& renderer = features::chams::g_renderer;
    if (!renderer.ensure_vpk() || !renderer.vpk_ready())
        return;

    g_settings.models.clear();
    for (const auto& path : renderer.vpk().list_prefix("models/weapons/"))
    {
        if (path.find("knife") == std::string::npos && path.find("bayonet") == std::string::npos)
            continue;
        if (path.find(".vmdl_c") == std::string::npos)
            continue;
        if (path.find("/v_") == std::string::npos)
            continue;
        g_settings.models.push_back(path);
    }

    std::ranges::sort(g_settings.models);
    g_settings.models.erase(std::unique(g_settings.models.begin(), g_settings.models.end()),
                             g_settings.models.end());
    g_settings.selected_model = std::clamp(g_settings.selected_model, 0,
                                            std::max(0, static_cast<int>(g_settings.models.size()) - 1));
    g_settings.models_scanned = true;
}

const char* model_label(const std::string& path)
{
    const auto slash = path.find_last_of('/');
    const auto start = slash == std::string::npos ? 0 : slash + 1;
    return path.c_str() + start;
}

ID3D11ShaderResourceView* render_selected_knife()
{
    auto& renderer = features::chams::g_renderer;
    if (!renderer.ensure_vpk() || !renderer.vpk_ready())
        return nullptr;

    if (!g_settings.models_scanned)
        scan_knife_models();
    if (g_settings.models.empty())
        return nullptr;

    const auto selected = std::clamp(g_settings.selected_model, 0,
                                     static_cast<int>(g_settings.models.size()) - 1);
    return features::chams::g_preview.render(renderer.vpk(), g_settings.models[static_cast<std::size_t>(selected)],
                                             512, 512, nullptr);
}
}

void draw_knife_overlay_settings()
{
    card("knife_overlay", "KNIFE OVERLAY", 10,
         [&]
         {
             ImGui::TextWrapped("Cosmetic-only first-person overlay. This draws a 3D model over the screen; it does not change CS2's weapon or game state.");
             ImGui::Spacing();
             ImGui::Checkbox("Enable Knife Overlay", &g_settings.enabled);
             ImGui::Checkbox("Inspection Rotation", &g_settings.inspect);
             ImGui::SliderFloat("Overlay Scale", &g_settings.scale, 0.25f, 1.35f, "%.2f");
             ImGui::SliderFloat("Right Offset", &g_settings.right_offset, 0.0f, 500.0f, "%.0f px");
             ImGui::SliderFloat("Bottom Offset", &g_settings.bottom_offset, 0.0f, 500.0f, "%.0f px");

             if (ImGui::Button("Scan CS2 Knife Models"))
             {
                 g_settings.models_scanned = false;
                 scan_knife_models();
             }

             auto& renderer = features::chams::g_renderer;
             static_cast<void>(renderer.ensure_vpk());
             if (!renderer.vpk_ready())
             {
                 ImGui::TextDisabled("Waiting for CS2 model assets...");
             }
             else if (!g_settings.models_scanned)
             {
                 scan_knife_models();
             }

             if (!g_settings.models.empty())
             {
                 g_settings.selected_model = std::clamp(g_settings.selected_model, 0,
                                                         static_cast<int>(g_settings.models.size()) - 1);
                 if (ImGui::BeginCombo("Knife Model", model_label(
                         g_settings.models[static_cast<std::size_t>(g_settings.selected_model)])))
                 {
                     for (int i = 0; i < static_cast<int>(g_settings.models.size()); ++i)
                     {
                         const bool selected = g_settings.selected_model == i;
                         if (ImGui::Selectable(model_label(g_settings.models[static_cast<std::size_t>(i)]), selected))
                             g_settings.selected_model = i;
                         if (selected)
                             ImGui::SetItemDefaultFocus();
                     }
                     ImGui::EndCombo();
                 }
                 ImGui::TextDisabled("%d model assets found", static_cast<int>(g_settings.models.size()));
             }
             else if (g_settings.models_scanned)
             {
                 ImGui::TextDisabled("No compatible first-person knife models were found in the installed CS2 assets.");
             }

             if (!ui::bound_overlay().gpu_effects_enabled())
                 ImGui::TextWrapped("The existing Vesta GPU renderer must be enabled for the 3D overlay to render.");
         });
}

void draw_knife_overlay()
{
    if (!g_settings.enabled || !ui::bound_overlay().gpu_effects_enabled())
        return;

    auto& renderer = features::chams::g_renderer;
    if (!renderer.ensure_vpk() || !renderer.vpk_ready())
        return;

    if (!g_settings.models_scanned)
        scan_knife_models();
    if (g_settings.models.empty())
        return;

    const auto delta_time = std::clamp(ImGui::GetIO().DeltaTime, 0.0f, 1.0f);
    features::chams::g_preview.orbit(delta_time * (g_settings.inspect ? 2.8f : 0.16f));

    auto* texture = render_selected_knife();
    if (!texture)
        return;

    const auto display = ImGui::GetIO().DisplaySize;
    const auto image_size = 330.0f * g_settings.scale;
    const auto right = std::clamp(g_settings.right_offset, 0.0f, std::max(0.0f, display.x - image_size));
    const auto bottom = std::clamp(g_settings.bottom_offset, 0.0f, std::max(0.0f, display.y - image_size));
    const ImVec2 image_min{display.x - image_size - right, display.y - image_size - bottom};
    const ImVec2 image_max{image_min.x + image_size, image_min.y + image_size};
    const auto texture_id = static_cast<ImTextureID>(reinterpret_cast<std::uintptr_t>(texture));
    ImGui::GetBackgroundDrawList()->AddImage(ImTextureRef{texture_id}, image_min, image_max, {0, 0}, {1, 1},
                                             IM_COL32_WHITE);
}
}
