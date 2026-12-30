#pragma once
namespace rex::ui { class ImGuiDrawer; class Window; }
namespace ssf2t::save_states {
void CreateUi(rex::ui::ImGuiDrawer* drawer, rex::ui::Window* window);
void DetachUi();
void RequestOpen();
bool SlotsOpen();
}
