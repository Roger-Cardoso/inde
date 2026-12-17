#pragma once
#include <functional>
#include <string>
#include <vector>
namespace inde::ui {
struct TextPopupAction {
  std::string name, label, detail;
  std::function<void()> activate;
};
struct TextPopupActions {
  std::string title, notice;
  std::vector<TextPopupAction> items;
};
} // namespace inde::ui
