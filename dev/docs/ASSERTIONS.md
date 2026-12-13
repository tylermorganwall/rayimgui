# Assertion and fatal-path audit

ImGui and ImGuizmo compile with `IM_ASSERT` mapped to a private C++ exception.
Every public table call catches provider exceptions. The only user-triggerable
ImGuizmo entry used is Manipulate with validated matrices, enums, rectangles
and snap values. Internal ImGui/stb asserts use the same macro through the
pinned core's wrappers. File functions, implicit shell handlers, debug output,
and automatic settings/log paths are disabled. Default ImGui allocations use
a provider allocator that throws on failure rather than returning NULL to
placement new.

The custom GLFW input callbacks only write POD data into a fixed queue.
ImGui processing and possible assertions occur after polling returns. The
upstream ImGui GLFW platform backend is retained as an audit reference, but
is not compiled: its callbacks enter ImGui directly. The matching upstream
OpenGL3 renderer is compiled. The glfwr provider compiles its GLFW sources with upstream NDEBUG
release behavior; their assert() calls are not replaced by Rf_error or C++
throws. GLFW's ordinary error returns remain active. No additional abort/exit
calls were found in the selected GLFW sources. User inputs never reach
unchecked GLFW public functions directly.

The OpenGL3 renderer uses `imgl3wInit2` with GLFW's typed current-context
procedure resolver. It never invokes the embedded loader's default
`imgl3wInit`, which registers an atexit function and would be unsuitable for
an unloadable R provider. No loader callback remains registered after close.

Frame failure poisons the session, unwinds tracked scopes when possible,
restores the graphics context, and requires close. Cleanup does not dispatch
consumer callbacks. Tests inject allocation, post-initialization, callback,
assertion, unmatched-scope and presentation failures, then open a fresh session.

Limitations: allocation fault injection currently targets provider image/open
allocations, not every internal upstream allocation. Exhaustive out-of-memory
recovery of partially constructed third-party objects has not been proved.
OS/driver failures and Objective-C exceptions need platform-specific testing.
Do not interpret the bounded tests as a complete memory-safety proof.

Upstream diagnostic suppression pragmas and MSVC runtime-check suppression
macros were removed by a recorded patch after the CRAN-style pragma audit
flagged suppressed format, overflow and buffer diagnostics. Compiler diagnostics
remain active for the vendored implementation. rayimgui adds no `-w` or broad
warning suppression. Apple's
OpenGL deprecation warnings remain visible. Shader logs are captured into a
bounded native buffer; shader failure is propagated instead of continuing.
