// Renders the editor to a PNG without a host (visual check of the UI).
//   FotonJX3PSnapshot <output.png> [scale]
#include "../../src/PluginProcessor.h"

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;
    const juce::File out (juce::File::getCurrentWorkingDirectory().getChildFile (argc > 1 ? argv[1] : "snapshot.png"));
    const float scale = argc > 2 ? (float) std::atof (argv[2]) : 2.0f;

    FotonJX3PProcessor proc;
    std::unique_ptr<juce::AudioProcessorEditor> ed (proc.createEditor());
    ed->setVisible (true);
    const auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, scale);
    out.deleteFile();
    juce::FileOutputStream os (out);
    juce::PNGImageFormat().writeImageToStream (img, os);
    std::cout << out.getFullPathName() << " " << img.getWidth() << "x" << img.getHeight() << std::endl;
    ed.reset();
    return 0;
}
