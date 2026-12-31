#pragma once

#include "instructor/core/model.hpp"
#include "instructor/viewer/model_view.hpp"

#include <vtkRenderWindow.h>
#include <vtkSmartPointer.h>

#include <array>
#include <optional>
#include <set>
#include <string>

namespace instructor::viewer {

enum class Side { Isometric, Front, Back, Left, Right, Top, Bottom };

/// What a picture shows
struct PictureWish {
    Side from = Side::Isometric;
    std::optional<std::set<std::string>> parts{}; // Only these, by the IDs of parts or assemblies. All when there are none
    std::set<std::string> seeThrough{}; // By the IDs of parts, without assemblies
    std::set<std::string> highlighted{};
    double explosion = 0.0;                     // From 0 to 1, as in ModelView
    std::optional<std::array<double, 6>> area{}; // Fills the picture: least and largest x, y and z. Without it, all that is shown does
};

/// Makes pictures of one model again and again, without a window on the screen. Preparing a large model takes a while,
/// so keep it for the next picture.
class ModelPainter {
public:
    explicit ModelPainter(const core::Model& model);
    ~ModelPainter();
    ModelPainter(const ModelPainter&) = delete;
    ModelPainter& operator=(const ModelPainter&) = delete;

    /// The bytes of a JPEG file. Empty when nothing can be drawn. It takes over the OpenGL context of this thread.
    [[nodiscard]] std::string Picture(const PictureWish& wish);

private:
    std::set<std::string> parts_;
    ModelView view_;
    vtkSmartPointer<vtkRenderWindow> window_;
};

} // namespace instructor::viewer
