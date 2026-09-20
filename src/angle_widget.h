#ifndef RAYIMGUI_ANGLE_WIDGET_H
#define RAYIMGUI_ANGLE_WIDGET_H

// Private drawing geometry shared by the widget and its input regression checks.
// Public consumers supply only degrees and choose a circle or quarter-circle.
struct AngleLayout {
  ImVec2 center, input_center;
  float radius;
  bool quarter;

  AngleLayout(ImVec2 origin, ImVec2 size, bool quarter_) : quarter(quarter_) {
    const float margin = ImGui::GetFontSize() * 1.6f;
    if (quarter) {
      radius = std::max(1.f, std::min(size.x, size.y) - 2 * margin);
      center = ImVec2(origin.x + margin, origin.y + margin + radius);
      input_center = ImVec2(center.x + radius * .42f, center.y - radius * .38f);
    } else {
      radius = std::max(1.f, std::min(size.x, size.y) / 2 - margin);
      center = input_center = ImVec2(origin.x + size.x / 2, origin.y + size.y / 2);
    }
  }

  ImVec2 point(double degrees, float length) const {
    const double radians = degrees * 3.14159265358979323846 / 180;
    return quarter ? ImVec2(center.x + length * std::cos(radians),
                            center.y - length * std::sin(radians))
                   : ImVec2(center.x + length * std::sin(radians),
                            center.y - length * std::cos(radians));
  }

  double angle(ImVec2 mouse) const {
    const double x = mouse.x - center.x, y = center.y - mouse.y;
    if (quarter) {
      return std::clamp(std::atan2(y, x) * 180 / 3.14159265358979323846, 0.0, 90.0);
    }
    const double degrees = std::atan2(x, y) * 180 / 3.14159265358979323846;
    return degrees < 0 ? degrees + 360 : degrees;
  }

  bool on_track(ImVec2 mouse, float tolerance) const {
    const double x = mouse.x - center.x, y = center.y - mouse.y;
    return std::abs(std::hypot(x, y) - radius) <= tolerance &&
           (!quarter || (x >= -tolerance && y >= -tolerance));
  }
};

// The arc and the number are separate ImGui items with stable IDs. Merge their
// interaction flags so callers can wait for either a drag or text edit to finish.
static uint32_t angle_widget(const rayimgui_widget_v1& w, const std::string& label,
                             const std::string& stable) {
  const bool quarter = (w.options & RAYIMGUI_ANGLE_QUARTER) != 0;
  if (ImGui::GetCurrentWindow()->SkipItems) {
    return 0;
  }
  ImGui::PushID(stable.c_str());
  ImGui::BeginGroup();
  if (!label.empty()) {
    // Keep label/canvas alignment stable beside other controls with framed text.
    ImGui::AlignTextToFramePadding();
    ImGui::TextUnformatted(label.c_str());
  }
  const float scale = ImGui::GetFontSize() / 13.f;
  const float available = std::max(1.f, ImGui::GetContentRegionAvail().x);
  const float width = std::min(w.width > 0 ? w.width : 120 * scale, available);
  const ImVec2 size(width, w.height > 0 ? w.height : width);
  const ImVec2 origin = ImGui::GetCursorScreenPos();
  const AngleLayout layout(origin, size, quarter);
  ImGui::Dummy(size);
  const ImVec2 after = ImGui::GetCursorScreenPos();
  const bool visible = ImGui::IsItemVisible();
  uint32_t flags = visible ? RAYIMGUI_VISIBLE : 0;
  if (visible) {
    const float handle_radius = 6 * scale, hit_radius = 11 * scale;
    const double shown = quarter ? std::clamp(*w.numbers, 0.0, 90.0) : *w.numbers;
    const auto handle = layout.point(shown, layout.radius);
    // Clicking the track also places the handle. Its open center does not claim
    // clicks, so the embedded numeric input keeps normal focus and text editing.
    const bool over_track = layout.on_track(ImGui::GetIO().MousePos, hit_radius);
    ImGui::SetCursorScreenPos(
        over_track ? origin : ImVec2(handle.x - hit_radius, handle.y - hit_radius));
    ImGui::InvisibleButton("##angle_handle",
                           over_track ? size : ImVec2(2 * hit_radius, 2 * hit_radius));
    bool changed = false;
    if (ImGui::IsItemActive() && ImGui::IsMouseDown(ImGuiMouseButton_Left)) {
      const auto mouse = ImGui::GetIO().MousePos;
      // At the center direction is undefined; keep the last valid angle there.
      if (std::hypot(mouse.x - layout.center.x, mouse.y - layout.center.y) > scale) {
        const double value = std::clamp(layout.angle(mouse), w.minimum, w.maximum);
        changed = value != *w.numbers;
        *w.numbers = value;
        if (changed) {
          ImGui::MarkItemEdited(ImGui::GetItemID());
        }
      }
    }
    const uint32_t handle_flags = item_flags(changed);
    flags |= handle_flags;

    auto* draw = ImGui::GetWindowDrawList();
    const auto track = ImGui::GetColorU32(ImGuiCol_Border);
    const auto muted = ImGui::GetColorU32(ImGuiCol_TextDisabled);
    const auto accent =
        ImGui::GetColorU32((handle_flags & RAYIMGUI_ACTIVE) ? ImGuiCol_SliderGrabActive
                                                            : ImGuiCol_SliderGrab);
    if (quarter) {
      draw->PathArcTo(layout.center, layout.radius, -IM_PI / 2, 0, 48);
      draw->PathStroke(track, 0, 2 * scale);
      draw->AddLine(layout.center, layout.point(0, layout.radius), track);
      draw->AddLine(layout.center, layout.point(90, layout.radius), track);
    } else {
      draw->AddCircle(layout.center, layout.radius, track, 96, 2 * scale);
    }
    const int tick_step = quarter ? 15 : 30;
    const int end = quarter ? 90 : 330;
    for (int degrees = 0; degrees <= end; degrees += tick_step) {
      const bool major = degrees % (quarter ? 30 : 90) == 0;
      draw->AddLine(layout.point(degrees, layout.radius - (major ? 6 : 3) * scale),
                    layout.point(degrees, layout.radius + 2 * scale),
                    muted);
      if (major) {
        char text[16];
        std::snprintf(text, sizeof(text), "%d", degrees);
        const auto position = layout.point(degrees, layout.radius + 12 * scale);
        const auto extent = ImGui::CalcTextSize(text);
        draw->AddText(
            ImVec2(position.x - extent.x / 2, position.y - extent.y / 2), muted, text);
      }
    }
    // Read the edited value again so the handle follows this frame's drag.
    const auto endpoint = layout.point(
        quarter ? std::clamp(*w.numbers, 0.0, 90.0) : *w.numbers, layout.radius);
    // Start outside the numeric field to keep its text unobscured.
    const float input_width =
        std::min(64 * scale, layout.radius * (quarter ? .72f : 1.25f));
    if (!quarter) {
      draw->AddLine(
          layout.point(*w.numbers, input_width * .6f), endpoint, accent, scale);
    }
    draw->AddCircleFilled(
        endpoint, handle_radius + 2 * scale, ImGui::GetColorU32(ImGuiCol_WindowBg));
    draw->AddCircleFilled(endpoint, handle_radius, accent);
    draw->AddCircle(
        endpoint, handle_radius, ImGui::GetColorU32(ImGuiCol_Text), 0, scale);

    ImGui::SetCursorScreenPos(
        ImVec2(layout.input_center.x - input_width / 2,
               layout.input_center.y - ImGui::GetFrameHeight() / 2));
    ImGui::SetNextItemWidth(input_width);
    const double before_input = *w.numbers;
    bool typed = ImGui::InputScalar(
        "##angle_value", ImGuiDataType_Double, w.numbers, nullptr, nullptr, "%.1f");
    if (typed) {
      // Reject non-finite text before it can reach renderer math. Numeric input
      // may retain below-horizon values even though the quarter arc spans 0..90.
      *w.numbers = std::isfinite(*w.numbers)
                       ? std::clamp(*w.numbers, w.minimum, w.maximum)
                       : before_input;
    }
    flags |= item_flags(typed);
  }
  ImGui::SetCursorScreenPos(after);
  ImGui::EndGroup();
  ImGui::PopID();
  return flags;
}
#endif
