#pragma once
#include <JuceHeader.h>
// Integrate this component into the future plugin editor after a rendered WAV exists.
// This is an integration example, not yet wired to the processor.
class DragOutButton : public juce::TextButton {
public:
    DragOutButton() : juce::TextButton("DRAG WAV TO PLAYLIST") {}
    void setRenderedFile(juce::File file) { renderedFile = std::move(file); }
    void mouseDrag(const juce::MouseEvent& e) override {
        if (started || e.getDistanceFromDragStart() < 6 || !renderedFile.existsAsFile()) return;
        started = true;
        juce::DragAndDropContainer::performExternalDragDropOfFiles(
            juce::StringArray{renderedFile.getFullPathName()}, false, this,
            [safe = juce::Component::SafePointer<DragOutButton>(this)]() { if (safe) safe->started = false; });
    }
    void mouseUp(const juce::MouseEvent& e) override { juce::TextButton::mouseUp(e); if (!renderedFile.existsAsFile()) started=false; }
private:
    juce::File renderedFile;
    bool started=false;
};
