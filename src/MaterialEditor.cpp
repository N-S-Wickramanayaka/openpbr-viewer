#include "MaterialEditor.h"

#include <imgui.h>

#include <algorithm>
#include <cstring>

void drawMaterialEditor(Model& model, int& selected)
{
    ImGui::Begin("Material", nullptr, ImGuiWindowFlags_AlwaysAutoResize);   // as wide as the parameter names need
    ImGui::PushItemWidth(12.0f * ImGui::GetFontSize());
    if (model.materials.empty()) {
        ImGui::TextUnformatted("This model has no materials");
        ImGui::PopItemWidth();
        ImGui::End();
        return;
    }
    selected = std::clamp(selected, 0, int(model.materials.size()) - 1);   // the model may have changed

    if (ImGui::BeginCombo("Edit", model.materials[selected].name.c_str())) {
        for (int i = 0; i < int(model.materials.size()); ++i) {
            ImGui::PushID(i);   // names may repeat; the id keeps the entries apart
            if (ImGui::Selectable(model.materials[i].name.c_str(), i == selected)) selected = i;
            ImGui::PopID();
        }
        ImGui::EndCombo();
    }
    OpenPbrMaterial& material = model.materials[selected].openPbr;
    if (ImGui::Button("OpenPBR defaults")) material = OpenPbrMaterial{};
    ImGui::TextDisabled("The model's textures multiply these values");

    const char* group = "";
    for (const OpenPbrParameter& p : openPbrParameters()) {
        if (std::strcmp(group, p.group) != 0) ImGui::SeparatorText(p.group);
        group = p.group;
        if (p.number) ImGui::SliderFloat(p.name, &(material.*p.number), p.low, p.high);
        else ImGui::ColorEdit3(p.name, &(material.*p.color).x, ImGuiColorEditFlags_Float);
    }
    ImGui::PopItemWidth();
    ImGui::End();
}
