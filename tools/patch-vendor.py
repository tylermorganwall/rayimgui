#!/usr/bin/env python3
"""Apply reviewed host-lifecycle and renderer-error patches after vendor.py."""
import difflib
import hashlib
import json
import pathlib
import re

root = pathlib.Path(__file__).resolve().parent.parent
manifest_path = root / "inst/vendor/manifest.json"
manifest = json.loads(manifest_path.read_text())


def patch(library, name, transform):
    path = root / "src/vendor" / library / name
    original = path.read_text()
    changed = transform(original)
    if changed == original:
        raise SystemExit("Patch input already changed: " + str(path))
    path.write_text(changed)
    patch_dir = root / "inst/vendor/patches"
    patch_dir.mkdir(exist_ok=True)
    patch_name = library + "-" + path.name + ".patch"
    (patch_dir / patch_name).write_text("".join(difflib.unified_diff(
        original.splitlines(True), changed.splitlines(True),
        fromfile="a/" + name, tofile="b/" + name)))
    entry = next(x for x in manifest if x["name"] == library)
    entry["patches"].append(patch_name)
    entry.setdefault("patched_files", {})[name] = hashlib.sha256(path.read_bytes()).hexdigest()


def cocoa(text):
    start = text.index("    _glfw.ns.delegate = [[GLFWApplicationDelegate alloc] init];")
    end = text.index("    NSEvent* (^block)", start)
    text = text[:start] + '''    // rimgui: preserve an existing R/RStudio application delegate.
    if ([NSApp delegate] == nil)
    {
        _glfw.ns.delegate = [[GLFWApplicationDelegate alloc] init];
        if (_glfw.ns.delegate == nil)
        {
            _glfwInputError(GLFW_PLATFORM_ERROR, "Cocoa: Failed to create application delegate");
            return GLFW_FALSE;
        }
        [NSApp setDelegate:_glfw.ns.delegate];
    }
    else if (![[NSRunningApplication currentApplication] isFinishedLaunching])
    {
        _glfwInputError(GLFW_PLATFORM_ERROR, "Cocoa: Host application has not finished launching");
        return GLFW_FALSE;
    }

''' + text[end:]
    text = text.replace('''    // Press and Hold prevents some keys from emitting repeated characters
    NSDictionary* defaults = @{@"ApplePressAndHoldEnabled":@NO};
    [[NSUserDefaults standardUserDefaults] registerDefaults:defaults];''',
                        "    // rimgui: leave the host's keyboard preferences unchanged.")
    text = text.replace("        [NSApp setDelegate:nil];",
                        "        if ([NSApp delegate] == _glfw.ns.delegate)\n            [NSApp setDelegate:nil];")
    # The monitor must not redispatch command-key events to unrelated host windows.
    text = text.replace("        if ([event modifierFlags] & NSEventModifierFlagCommand)",
                        '        if ([[[NSApp keyWindow] contentView] isKindOfClass:NSClassFromString(@"RimguiGLFWContentView")] &&\n            ([event modifierFlags] & NSEventModifierFlagCommand))')
    return text


def diagnostics(text):
    # Keep diagnostics and runtime safety checks enabled, including for vendor
    # code. Retain non-diagnostic pragmas such as the redundant pragma once.
    lines = []
    for line in text.splitlines(True):
        if re.match(r"\s*#pragma\s+(?:(?:clang|GCC)\s+diagnostic|warning\s*\()", line):
            continue
        if "#define IM_MSVC_RUNTIME_CHECKS_" in line and "__pragma" in line:
            line = line.split("__pragma", 1)[0].rstrip() + "\n"
        lines.append(line)
    return "".join(lines)


def renderer(text):
    # Keep compiler/linker diagnostics in a bounded provider-owned native buffer.
    # Called only from provider C++ code, never from an OS callback.
    text = text.replace('#include "imgui_impl_opengl3.h"',
                        '#include "imgui_impl_opengl3.h"\n#include "renderer_diagnostics.h"')
    text = text.replace("fprintf(stderr,", "rimgui_renderer_diagnostic(")
    # Use GLFW's current-context resolver. The default loader registers an
    # atexit callback, which must never outlive an R-unloaded provider DLL.
    text = text.replace("imgl3wInit()", "imgl3wInit2(rimgui_gl_get_proc)")
    text = text.replace('    CheckShader(vert_handle, "vertex shader");',
                        '    bool shaders_ok = CheckShader(vert_handle, "vertex shader");')
    text = text.replace('    CheckShader(frag_handle, "fragment shader");',
                        '    shaders_ok = CheckShader(frag_handle, "fragment shader") && shaders_ok;')
    text = text.replace('    CheckProgram(bd->ShaderHandle, "shader program");',
                        '    shaders_ok = CheckProgram(bd->ShaderHandle, "shader program") && shaders_ok;')
    text = text.replace('    bd->AttribLocationTex = glGetUniformLocation',
                        '''    // rimgui: reject failed shaders after deleting both temporary shaders.
    if (!shaders_ok)
    {
        glDeleteProgram(bd->ShaderHandle);
        bd->ShaderHandle = 0;
        glBindTexture(GL_TEXTURE_2D, last_texture);
        glBindBuffer(GL_ARRAY_BUFFER, last_array_buffer);
#ifdef IMGUI_IMPL_OPENGL_MAY_HAVE_BIND_BUFFER_PIXEL_UNPACK
        if (bd->GlVersion >= 210) glBindBuffer(GL_PIXEL_UNPACK_BUFFER, last_pixel_unpack_buffer);
#endif
#ifdef IMGUI_IMPL_OPENGL_USE_VERTEX_ARRAY
        glBindVertexArray(last_vertex_array);
#endif
        return false;
    }

    bd->AttribLocationTex = glGetUniformLocation''')
    return diagnostics(text)


def gizmo(text):
    text = text.replace("gContext.mYMax = gContext.mY + gContext.mXMax;",
                        "gContext.mYMax = gContext.mY + height; // rimgui: vertical viewport bound")
    text = text.replace('#include "ImGuizmo.h"', '#include "ImGuizmo.h"\n#include <cmath>')
    start = text.index("   static int GetScaleType(OPERATION op)\n   {")
    end = text.index("   static int GetRotateType", start)
    scale = text[start:end]
    scale = scale.replace('''         const float len = IntersectRayPlane(gContext.mRayOrigin, gContext.mRayVector, BuildPlan(gContext.mModelLocal.v.position, dirAxis));
         vec_t posOnPlan = gContext.mRayOrigin + gContext.mRayVector * len;''', '''         // rimgui: pick the visible screen segment, not a ray projected onto
         // an axis-normal plane (which can intersect at the camera itself).
         if (!belowAxisLimit || isAxisMasked)
            continue;''')
    scale = scale.replace("         const ImVec2 posOnPlanScreen = worldToPos(posOnPlan, gContext.mViewProjection);",
                          "         const ImVec2 posOnPlanScreen = io.MousePos;")
    text = text[:start] + scale + text[end:]
    start = text.index("   static bool HandleScale(")
    end = text.index("   static bool HandleRotation", start)
    scale = text[start:end]
    scale = scale.replace('''            gContext.mbUsing = true;
            gContext.mEditingID = gContext.GetCurrentID();
            gContext.mCurrentOperation = type;
            const vec_t movePlanNormal[] = { gContext.mModelLocal.v.up, gContext.mModelLocal.v.dir, gContext.mModelLocal.v.right, gContext.mModelLocal.v.dir, gContext.mModelLocal.v.up, gContext.mModelLocal.v.right, -gContext.mCameraDir };
            // pickup plan

            gContext.mTranslationPlan = BuildPlan(gContext.mModelLocal.v.position, movePlanNormal[type - MT_SCALE_X]);''', '''            // rimgui: use a plane containing the scale axis and facing the
            // camera. A fixed local-axis plane can be edge-on to the mouse ray.
            vec_t planeNormal = -gContext.mCameraDir;
            if (type >= MT_SCALE_X && type <= MT_SCALE_Z)
            {
               const vec_t& axis = gContext.mModelLocal.component[type - MT_SCALE_X];
               const vec_t toCamera = gContext.mIsOrthographic ? -gContext.mCameraDir :
                  Normalized(gContext.mCameraEye - gContext.mModelLocal.v.position);
               planeNormal = toCamera - axis * Dot(axis, toCamera);
               if (planeNormal.LengthSq() <= FLT_EPSILON)
                  return false;
               planeNormal.Normalize();
            }
            if (fabsf(Dot(planeNormal, gContext.mRayVector)) < FLT_EPSILON)
               return false;
            gContext.mbUsing = true;
            gContext.mEditingID = gContext.GetCurrentID();
            gContext.mCurrentOperation = type;
            gContext.mTranslationPlan = BuildPlan(gContext.mModelLocal.v.position, planeNormal);''')
    scale = scale.replace('''            float ratio = Dot(axisValue, baseVector + delta) / Dot(axisValue, baseVector);

            gContext.mScale[axisIndex] = max(ratio, 0.001f);''', '''            // rimgui: retain the last scale for a degenerate intersection.
            const float divisor = Dot(axisValue, baseVector);
            if (fabsf(divisor) > FLT_EPSILON * fabsf(gContext.mScreenFactor) &&
                fabsf(gContext.mTranslationPlan.Dot3(gContext.mRayVector)) > FLT_EPSILON)
            {
               const float ratio = Dot(axisValue, baseVector + delta) / divisor;
               if (std::isfinite(ratio))
                  gContext.mScale[axisIndex] = max(ratio, 0.001f);
            }''')
    return text[:start] + scale + text[end:]


patch("glfw", "src/cocoa_init.m", cocoa)
patch("imgui", "backends/imgui_impl_opengl3.cpp", renderer)
patch("imguizmo", "ImGuizmo.cpp", gizmo)
for name in ["imgui.h", "imgui_internal.h", "imgui.cpp", "imgui_draw.cpp",
             "imgui_tables.cpp", "imgui_widgets.cpp", "imstb_textedit.h",
             "imstb_truetype.h", "backends/imgui_impl_glfw.cpp"]:
    patch("imgui", name, diagnostics)
manifest_path.write_text(json.dumps(manifest, indent=2) + "\n")
