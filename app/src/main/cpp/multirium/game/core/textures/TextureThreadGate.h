#pragma once
#include <thread>
namespace AstcPreview {
// External synchronization is required. Only explicit engine lifecycle sites
// may bind this gate. A rejected request never changes ownership.
class TextureThreadGate {
    std::thread::id owner{};
public:
    bool BindCurrent() {
        const auto current=std::this_thread::get_id();
        const bool changed=owner!=current;
        owner=current;
        return changed;
    }
    bool IsCurrent() const { return owner==std::this_thread::get_id(); }
};
}
