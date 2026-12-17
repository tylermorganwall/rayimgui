#ifndef RAYIMGUI_FILE_PICKER_H
#define RAYIMGUI_FILE_PICKER_H

static std::filesystem::path picker_path(const std::string& bytes) {
#ifdef __cpp_char8_t
  return std::filesystem::path(std::u8string(bytes.begin(), bytes.end()));
#else
  return std::filesystem::u8path(bytes);
#endif
}

// Directory contents are cached while the dialog is open. Only navigation or
// Refresh touches the filesystem; ordinary GUI frames just draw these entries.
static void load_directory(FilePickerState& state, std::filesystem::path directory) {
  std::error_code error;
  directory = std::filesystem::absolute(directory, error);
  if (error || !std::filesystem::is_directory(directory, error)) {
    state.error = "Choose an existing, readable directory.";
    return;
  }
  std::vector<FilePickerEntry> entries;
  std::filesystem::directory_iterator it(directory, error), end;
  while (!error && it != end) {
    std::error_code entry_error;
    const bool folder = it->is_directory(entry_error);
    if (!entry_error && (folder || it->is_regular_file(entry_error))) {
      auto name = it->path().filename().u8string();
      entries.push_back({std::string(name.begin(), name.end()), folder});
    }
    it.increment(error);
  }
  if (error) {
    state.error = "Cannot read this directory: " + error.message();
    return;
  }
  std::sort(entries.begin(), entries.end(), [](const auto& a, const auto& b) {
    return a.directory != b.directory ? a.directory > b.directory : a.name < b.name;
  });
  auto utf8 = directory.lexically_normal().u8string();
  state.directory.assign(utf8.begin(), utf8.end());
  std::snprintf(state.location, sizeof(state.location), "%s", state.directory.c_str());
  state.entries = std::move(entries);
  state.selected.clear();
  state.error.clear();
}

static uint32_t file_picker(Session& session, rayimgui_widget_v1& w,
                            const std::string& stable) {
  auto& state = session.file_picker;
  const float gap = ImGui::GetStyle().ItemSpacing.x;
  const float button_width =
      ImGui::CalcTextSize("Browse...").x + 2 * ImGui::GetStyle().FramePadding.x;
  const float width = w.width > 0 ? w.width : ImGui::GetContentRegionAvail().x;
  const std::string popup = "Choose file###file-picker-" + std::to_string(w.id);
  ImGui::BeginGroup();
  ImGui::SetNextItemWidth(std::max(40.f, width - button_width - gap));
  const bool typed = ImGui::InputText(stable.c_str(), w.text, w.text_capacity);
  uint32_t flags = item_flags(typed);
  ImGui::SameLine();
  const bool browse =
      ImGui::Button(("Browse...###browse-" + std::to_string(w.id)).c_str());
  flags |= item_flags(false) & (RAYIMGUI_BEGIN | RAYIMGUI_ACTIVE);
  ImGui::EndGroup();
  // A tooltip/validation decoration must refer to the path row, not a popup item.
  const auto row = GImGui->LastItemData;
  if (browse) {
    std::filesystem::path path = picker_path(w.text);
    if (w.text[0] == '~' && (w.text[1] == '/' || w.text[1] == '\0')) {
      if (const char* home = std::getenv("HOME")) {
        path = picker_path(home) / picker_path(w.text[1] ? w.text + 2 : "");
      }
    }
    std::error_code error;
    if (!std::filesystem::is_directory(path, error)) {
      path = path.parent_path();
    }
    if (path.empty() || !std::filesystem::is_directory(path, error)) {
      path = std::filesystem::current_path(error);
    }
    load_directory(state, path);
    ImGui::OpenPopup(popup.c_str());
  }
  ImGui::SetNextWindowSize(ImVec2(560, 420), ImGuiCond_FirstUseEver);
  bool open = true;
  if (ImGui::BeginPopupModal(popup.c_str(), &open)) {
    ImGui::SetNextItemWidth(-70);
    const bool navigate = ImGui::InputText("##directory",
                                           state.location,
                                           sizeof(state.location),
                                           ImGuiInputTextFlags_EnterReturnsTrue);
    ImGui::SameLine();
    if (ImGui::Button("Go") || navigate) {
      load_directory(state, picker_path(state.location));
    }
    if (ImGui::Button("Up")) {
      load_directory(state, picker_path(state.directory).parent_path());
    }
    ImGui::SameLine();
    if (ImGui::Button("Refresh")) {
      load_directory(state, picker_path(state.directory));
    }
    ImGui::SameLine();
    ImGui::Checkbox("Show hidden files", &state.show_hidden);
    std::string next_directory;
    bool choose = false;
    ImGui::BeginChild("Files",
                      ImVec2(0, -3 * ImGui::GetFrameHeightWithSpacing()),
                      ImGuiChildFlags_Borders);
    ImGuiListClipper clipper;
    // Filtering before clipping keeps hidden files from creating blank rows.
    std::vector<size_t> visible;
    for (size_t i = 0; i < state.entries.size(); ++i) {
      if (state.show_hidden || state.entries[i].name.empty() ||
          state.entries[i].name.front() != '.') {
        visible.push_back(i);
      }
    }
    clipper.Begin(static_cast<int>(visible.size()));
    while (clipper.Step()) {
      for (int i = clipper.DisplayStart; i < clipper.DisplayEnd; ++i) {
        const auto& entry = state.entries[visible[i]];
        ImGui::PushID(i);
        const std::string label = (entry.directory ? "[Folder] " : "") + entry.name;
        if (ImGui::Selectable(label.c_str(),
                              state.selected == entry.name,
                              ImGuiSelectableFlags_AllowDoubleClick)) {
          if (entry.directory) {
            next_directory = entry.name;
          } else {
            state.selected = entry.name;
            choose = ImGui::IsMouseDoubleClicked(0);
          }
        }
        ImGui::PopID();
      }
    }
    ImGui::EndChild();
    if (!next_directory.empty()) {
      load_directory(state,
                     picker_path(state.directory) /
                         picker_path(next_directory));
    }
    ImGui::TextUnformatted(state.selected.empty() ? "Select a file"
                                                  : state.selected.c_str());
    ImGui::BeginDisabled(state.selected.empty());
    choose = ImGui::Button("Open") || choose;
    ImGui::EndDisabled();
    ImGui::SameLine();
    if (ImGui::Button("Cancel")) {
      ImGui::CloseCurrentPopup();
    }
    if (choose) {
      const auto path = picker_path(state.directory) /
                        picker_path(state.selected);
      std::error_code error;
      const auto utf8 = path.u8string();
      if (!std::filesystem::is_regular_file(path, error)) {
        state.error =
            "This file is no longer available. Refresh and select another file.";
      } else if (utf8.size() >= w.text_capacity) {
        state.error = "This path is too long for the input field.";
      } else {
        std::memcpy(w.text, utf8.data(), utf8.size());
        w.text[utf8.size()] = '\0';
        flags |= RAYIMGUI_CHANGED | RAYIMGUI_COMMIT;
        ImGui::CloseCurrentPopup();
      }
    }
    if (!state.error.empty()) {
      ImGui::TextWrapped("%s", state.error.c_str());
    }
    ImGui::EndPopup();
  }
  GImGui->LastItemData = row;
  return flags;
}
#endif
