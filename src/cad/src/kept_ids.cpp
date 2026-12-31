#include "kept_ids.hpp"

#include "copy_names.hpp"
#include "instructor/core/model_changes.hpp"
#include "spark3d/kernel/kernel_adapter.hpp"

#include <algorithm>
#include <cmath>
#include <functional>
#include <set>
#include <string>
#include <vector>

namespace instructor::cad {

namespace {

using core::Node;
using spark3d::kernel::BoundingBox;
using spark3d::kernel::KernelAdapter;

/// The last name in an ID, as "Shaft" in "Pump/Shaft"
std::string LastName(const std::string& id) {
    return id.substr(id.rfind('/') + 1); // All of it when there is no "/"
}

/// "Pattern1" for "Pattern1#2", which is the second one with this name
std::string WithoutCount(const std::string& name) {
    return name.substr(0, name.rfind('#'));
}

void AddParts(const Node& node, std::vector<const Node*>& parts) {
    if (!node.shape.IsNull()) {
        parts.push_back(&node);
    }
    for (const auto& child : node.children) {
        AddParts(child, parts);
    }
}

/// How far the corners of the boxes around two parts are apart at most, in millimeters. Fast, because the kernel keeps
/// the boxes. Negative when a part has none
double BoxesApart(const Node& a, const Node& b, double* size = nullptr) {
    const auto one = KernelAdapter::ComputeBoundingBox(a.shape);
    const auto other = KernelAdapter::ComputeBoundingBox(b.shape);
    if (!one || !other) {
        return -1.0;
    }
    if (size) {
        *size = std::hypot(one.value.SizeX(), one.value.SizeY(), one.value.SizeZ());
    }
    const auto apart = [](const core::Vec3& from, const core::Vec3& to) { return std::max({std::abs(from.x - to.x), std::abs(from.y - to.y), std::abs(from.z - to.z)}); };
    return std::max(apart(one.value.min, other.value.min), apart(one.value.max, other.value.max));
}

bool IsSamePart(const Node& a, const Node& b) {
    double size = 0.0;
    const double apart = BoxesApart(a, b, &size);
    const bool canBe = apart >= 0.0 && apart <= 0.01 * size + 0.01; // Rules out nearly all others
    return canBe && core::IsSameInPlace(a.shape, b.shape);
}

/// The same part, or an assembly that has at least half of its parts in common with the other one
bool IsSame(const Node& a, const Node& b) {
    if (a.IsAssembly() != b.IsAssembly()) {
        return false;
    }
    if (!a.IsAssembly()) {
        return IsSamePart(a, b);
    }
    std::vector<const Node*> parts;
    std::vector<const Node*> others;
    AddParts(a, parts);
    AddParts(b, others);
    const auto most = std::max(parts.size(), others.size());
    std::size_t common = 0;
    for (const auto* part : parts) {
        const auto same = std::ranges::find_if(others, [part](const Node* other) { return IsSamePart(*part, *other); });
        if (same != others.end()) {
            others.erase(same);
            ++common;
        }
    }
    return common > 0 && 2 * common >= most;
}

/// Without a close look, for nodes with the same name
bool IsNearlyThere(const Node& a, const Node& b) {
    constexpr double kNear = 1.0e-3; // Millimeters
    if (a.IsAssembly() || b.IsAssembly()) {
        return a.IsAssembly() && b.IsAssembly() && IsSame(a, b);
    }
    const double apart = BoxesApart(a, b);
    return apart >= 0.0 && apart <= kNear;
}

/// How much of the room of both parts together is in both of them, from 0 to 1
double SharedRoom(const Node& a, const Node& b) {
    const auto one = KernelAdapter::ComputeBoundingBox(a.shape);
    const auto other = KernelAdapter::ComputeBoundingBox(b.shape);
    if (!one || !other) {
        return 0.0;
    }
    const auto room = [](const BoundingBox& box) { return box.SizeX() * box.SizeY() * box.SizeZ(); };
    const auto shared = [](double min, double max, double otherMin, double otherMax) { return std::max(0.0, std::min(max, otherMax) - std::max(min, otherMin)); };
    const auto& [min, max] = one.value;
    const auto& [otherMin, otherMax] = other.value;
    const double both = shared(min.x, max.x, otherMin.x, otherMax.x) * shared(min.y, max.y, otherMin.y, otherMax.y) * shared(min.z, max.z, otherMin.z, otherMax.z);
    const double all = room(one.value) + room(other.value) - both;
    return all > 0.0 ? both / all : 0.0;
}

/// The nodes in one assembly, or at the top, before and now
class Level {
public:
    Level(const std::vector<Node>& before, std::vector<Node>& now) : now_(now), olds_(now.size(), nullptr) {
        for (const auto& node : before) {
            left_.push_back(&node);
        }
    }

    /// Which node of before each of now is, or null for a new one
    const std::vector<const Node*>& Find() {
        const auto hasItsName = [](const Node& old, const Node& node) { return LastName(old.id) == LastName(node.id); };
        Pair([&](const Node& old, const Node& node) { return hasItsName(old, node) && IsNearlyThere(old, node); });
        // Before the name alone, because a new part can have the number that a copy had until now.
        Pair(IsSame);
        Pair(hasItsName);
        PairCopies();
        return olds_;
    }

private:
    void Pair(const std::function<bool(const Node&, const Node&)>& isSame) {
        for (std::size_t i = 0; i < now_.size(); ++i) {
            if (olds_[i]) {
                continue;
            }
            const auto old = std::ranges::find_if(left_, [&](const Node* each) { return isSame(*each, now_[i]); });
            if (old != left_.end()) {
                olds_[i] = *old;
                left_.erase(old);
            }
        }
    }

    /// Those that lost the name of a mirror or a pattern, and have another shape since
    void PairCopies() {
        const auto old = std::vector<const Node*>(left_);
        for (const auto* copy : old) {
            if (copy->IsAssembly() || !IsNameOfFeature(WithoutCount(LastName(copy->id)))) {
                continue;
            }
            double most = 0.5;
            std::size_t best = now_.size();
            for (std::size_t i = 0; i < now_.size(); ++i) {
                if (const double room = olds_[i] || now_[i].IsAssembly() ? 0.0 : SharedRoom(*copy, now_[i]); room > most) {
                    most = room;
                    best = i;
                }
            }
            if (best < now_.size()) {
                olds_[best] = copy;
                std::erase(left_, copy);
            }
        }
    }

    std::vector<Node>& now_;
    std::vector<const Node*> olds_;
    std::vector<const Node*> left_; // Those of before that are none of now yet
};

void KeepIdsIn(const std::vector<Node>& before, std::vector<Node>& now, const std::string& parent) {
    const auto olds = Level(before, now).Find();
    std::set<std::string> taken; // Also those of parts that are gone, because the steps still know them
    for (const auto& node : before) {
        taken.insert(LastName(node.id));
    }
    for (std::size_t i = 0; i < now.size(); ++i) {
        const std::string name = LastName(olds[i] ? olds[i]->id : now[i].id);
        std::string free = name;
        for (int number = 2; !olds[i] && !taken.insert(free).second; ++number) {
            free = name + "#" + std::to_string(number);
        }
        now[i].id = parent + free;
        KeepIdsIn(olds[i] ? olds[i]->children : std::vector<Node>(), now[i].children, now[i].id + "/");
    }
}

} // namespace

void KeepIds(const core::Model& before, core::Model& now) {
    KeepIdsIn(before.roots, now.roots, {});
}

} // namespace instructor::cad
