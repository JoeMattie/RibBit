#include "Picture.h"

namespace iconsequence
{

juce::Result savePicture (juce::Component& component, const juce::File& file)
{
    const auto image = component.createComponentSnapshot (component.getLocalBounds());
    if (! image.isValid())
        return juce::Result::fail ("Could not draw the picture");

    juce::TemporaryFile unfinished { file };
    {
        juce::FileOutputStream stream { unfinished.getFile() };
        if (! stream.openedOk() || ! juce::PNGImageFormat().writeImageToStream (image, stream))
            return juce::Result::fail ("Could not write " + file.getFullPathName());
    }

    return unfinished.overwriteTargetFileWithTemporary()
               ? juce::Result::ok()
               : juce::Result::fail ("Could not write " + file.getFullPathName());
}

} // namespace iconsequence
