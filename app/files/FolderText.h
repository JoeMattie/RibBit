#pragma once

namespace iconsequence {

// The way to a folder as people know it: from their own folder on, such as Music/Band. Or else the whole path.
juce::String folderText(const juce::File& folder, const juce::File& home);

// Leaves out what is in the middle of such a text until it fits, as in Music/.../Band. The folder's own name stays, and
// so does each name by which it differs from one of the others.
juce::String shortFolderText(const juce::String& text, const juce::StringArray& others,
                             const std::function<bool(const juce::String&)>& fits);

} // namespace iconsequence
