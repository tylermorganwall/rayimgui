all: $(SHLIB)

$(OBJECTS): build_config.h rayimgui_config.h
provider.o r_api.o demo.o core_tests.o: ../inst/include/rayimgui/rayimgui_api.h internal.h
demo.o core_tests.o: editor_client.h
r_api.o backend_glfw.o: glfw_runtime.h
provider.o: angle_widget.h file_picker.h

vendor/imgui/%.o: vendor/imgui/%.cpp vendor/imgui/imgui.h vendor/imgui/imgui_internal.h
	$(CXX) $(ALL_CPPFLAGS) $(ALL_CXXFLAGS) -c $< -o $@
vendor/imguizmo/ImGuizmo.o: vendor/imguizmo/ImGuizmo.cpp vendor/imguizmo/ImGuizmo.h vendor/imgui/imgui.h
	$(CXX) $(ALL_CPPFLAGS) $(ALL_CXXFLAGS) -c $< -o $@
