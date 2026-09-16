#include "internal.h"
namespace rimgui {
class None final : public Backend {
public:
    float width = 800, height = 600;
    void open(const std::string &, uint32_t w, uint32_t h, bool) override {
        width = static_cast<float>(w); height = static_cast<float>(h);
        unsigned char *pixels; int x, y;
        ImGui::GetIO().Fonts->GetTexDataAsRGBA32(&pixels, &x, &y);
        ImGui::GetIO().Fonts->SetTexID(1);
    }
    void begin() override {
        auto &io = ImGui::GetIO();
        io.DisplaySize = ImVec2(width, height);
        io.DisplayFramebufferScale = ImVec2(1, 1);
    }
    void present() override {}
    void leave() noexcept override {}
    bool closing() const override { return false; }
    bool focused() const override { return true; }
    void upload(Texture &, bool) override {}
    void destroy(Texture &) noexcept override {}
    void shutdown() noexcept override {}
};
std::unique_ptr<Backend> none_backend() { return std::make_unique<None>(); }
}
