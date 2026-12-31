#include "window_jpeg.hpp"

#include <vtkJPEGWriter.h>
#include <vtkNew.h>
#include <vtkRenderWindow.h>
#include <vtkUnsignedCharArray.h>
#include <vtkWindowToImageFilter.h>

namespace instructor::viewer {

std::string JpegOf(vtkRenderWindow* window) {
    constexpr int kQuality = 90; // In percent
    const vtkNew<vtkWindowToImageFilter> image;
    image->SetInput(window);
    image->ReadFrontBufferOff();
    const vtkNew<vtkJPEGWriter> writer;
    writer->SetQuality(kQuality);
    writer->SetInputConnection(image->GetOutputPort());
    writer->WriteToMemoryOn();
    writer->Write();
    auto* bytes = writer->GetResult();
    return {bytes->GetNumberOfValues() > 0 ? reinterpret_cast<const char*>(bytes->GetPointer(0)) : "", static_cast<std::size_t>(bytes->GetNumberOfValues())};
}

} // namespace instructor::viewer
