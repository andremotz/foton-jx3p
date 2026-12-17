#include "PluginEditor.h"
#include "MidiMapping.h"

using namespace jx3p;
using ui::T;

namespace
{
const juce::String defaultHint =
    T ("Drag knobs (vertical, ⇧ = fine) or use the mouse wheel · Double-click = default · Switches: click");
}

FotonJX3PEditor::FotonJX3PEditor (FotonJX3PProcessor& p)
    : AudioProcessorEditor (p), proc (p), panel (p)
{
    setLookAndFeel (&look);
    addAndMakeVisible (content);
    content.addAndMakeVisible (panel);

    for (auto* b : { &prevButton, &nextButton, &presetButton, &menuButton, &panicButton })
        content.addAndMakeVisible (b);
    content.addAndMakeVisible (portBox);
    content.addAndMakeVisible (channelBox);

    prevButton.onClick = [this] { stepPreset (-1); };
    nextButton.onClick = [this] { stepPreset (1); };
    presetButton.onClick = [this] { showPresetMenu(); };
    menuButton.onClick = [this] { showPresetMenu(); };
    panicButton.onClick = [this] { proc.panic(); showHint ("Panic: note-offs and All Notes Off sent"); };

    prevButton.setTooltip ("Previous preset");
    nextButton.setTooltip ("Next preset");

    channelBox.addSectionHeading ("JX-3P receive channel");
    for (int ch = 1; ch <= 3; ++ch)
        channelBox.addItem ("Channel " + juce::String (ch), ch);
    channelBox.setSelectedId (proc.link.getChannel(), juce::dontSendNotification);
    channelBox.onChange = [this]
    {
        proc.setChannel (channelBox.getSelectedId());
        showHint ("MIDI channel " + juce::String (channelBox.getSelectedId())
                  + " - selected on the JX-3P with the Protect switch at power-on (PG-200 = 1, PG-200 Protect = 2, MIDI = 3)");
    };

    portBox.setTextWhenNothingSelected ("Select MIDI output...");
    portBox.onChange = [this] { portChosen(); };
    refreshPorts (true);

    panel.onParamHint = [this] (int i) { paramHint (i); };
    panel.onTextHint = [this] (const juce::String& s) { showHint (s); };
    panel.onManual = [this]
    {
        proc.sendAll();
        panel.manualButton().flash (300);
        showHint ("Manual: sending all 32 values to the JX-3P");
    };
    panel.onWrite = [this] { writePreset(); };

    showHint (defaultHint);
    if (proc.getWantedPortId().isEmpty() && proc.getSuggestedPortId().isNotEmpty() && proc.getOutput() == FotonJX3PProcessor::Output::directPort)
        showHint ("Not connected yet - select the MIDI output at the top right (the last used one is marked)");
    timerCallback();   // show the preset name right away

    // fixed aspect ratio, 60-200 %
    constrainer.setFixedAspectRatio ((double) designW / (double) designH);
    constrainer.setSizeLimits (designW * 6 / 10, designH * 6 / 10, designW * 2, designH * 2);
    setConstrainer (&constrainer);
    setResizable (true, true);
    setSize (designW, designH);

    startTimerHz (20);
}

FotonJX3PEditor::~FotonJX3PEditor()
{
    setLookAndFeel (nullptr);
}

void FotonJX3PEditor::paint (juce::Graphics& g) { g.fillAll (ui::col::foot); }

void FotonJX3PEditor::resized()
{
    const float s = (float) getWidth() / (float) designW;
    content.setBounds (0, 0, designW, designH);
    content.setTransform (juce::AffineTransform::scale (s));
}

// ---------------------------------------------------------------- Content

void FotonJX3PEditor::Content::resized()
{
    auto r = getLocalBounds();
    auto top = r.removeFromTop (topH).reduced (14, 8);
    r.removeFromBottom (footH);
    ed.panel.setBounds (r);

    ed.menuButton.setBounds (top.removeFromLeft (36));
    top.removeFromLeft (150);   // Name
    ed.channelBox.setBounds (top.removeFromRight (104));
    top.removeFromRight (8);
    ed.portBox.setBounds (top.removeFromRight (250));
    top.removeFromRight (24);   // status indicator
    top.removeFromRight (40);
    auto preset = top.withSizeKeepingCentre (juce::jmin (440, top.getWidth()), top.getHeight());
    ed.prevButton.setBounds (preset.removeFromLeft (34));
    ed.nextButton.setBounds (preset.removeFromRight (34));
    ed.presetButton.setBounds (preset.reduced (4, 0));

    ed.panicButton.setBounds (getWidth() - 14 - 64, designH - footH + 4, 64, footH - 8);
}

void FotonJX3PEditor::Content::paint (juce::Graphics& g)
{
    using namespace ui;
    // Top bar (flat)
    g.setColour (col::bar);
    g.fillRect (0, 0, designW, topH);
    g.setFont (font (19.0f, true));
    g.setColour (col::accent);
    g.drawText ("FotonJX3P", 58, 0, 140, topH, juce::Justification::centredLeft);

    // Preset field
    const auto pr = ed.prevButton.getBounds().getUnion (ed.nextButton.getBounds()).toFloat();
    g.setColour (col::field);
    g.fillRoundedRectangle (pr, 8.0f);

    // Connection status in front of the port selector
    const auto dot = juce::Rectangle<float> (10.0f, 10.0f).withCentre ({ (float) ed.portBox.getX() - 16.0f, (float) topH * 0.5f });
    const bool host = ed.proc.getOutput() == FotonJX3PProcessor::Output::hostMidiOut;
    const bool open = ed.proc.link.isOpen();
    const bool wanted = ed.proc.getWantedPortId().isNotEmpty();
    g.setColour (host ? juce::Colour (0xff5a8fd8) : open ? col::ok : wanted ? col::accent : juce::Colour (0xff55575c));
    g.fillEllipse (dot);
    if (open && ed.lastSent >= 0 && ! ed.proc.link.isIdle())
    {
        g.setColour (col::ok.withAlpha (0.35f));
        g.fillEllipse (dot.expanded (3.0f));
    }

    // Footer
    g.setColour (col::foot);
    g.fillRect (0, designH - footH, designW, footH);
    g.setFont (font (13.0f, false));
    g.setColour (juce::Colour (0xffe8e8e8));
    g.drawText (ed.hint, 22, designH - footH, designW - 420, footH, juce::Justification::centredLeft, true);

    g.setColour (juce::Colour (0xff9a9a9a));
    juce::String status;
    if (host)
        status = "Output: host MIDI out";
    else if (open)
        status = "Sent: " + juce::String (ed.proc.link.getSentCount());
    else
        status = wanted ? "Port unavailable" : "No MIDI output";
    if (ed.lastCc >= 0)
        status = "CC " + juce::String (ed.lastCc >> 8) + " = " + juce::String (ed.lastCc & 0xff) + "   " + status;
    g.drawText (status, designW - 420, designH - footH, 310, footH, juce::Justification::centredRight);
}

// ---------------------------------------------------------------- Hints

void FotonJX3PEditor::showHint (const juce::String& s)
{
    hint = s;
    content.repaint (0, designH - footH, designW, footH);
}

void FotonJX3PEditor::paramHint (int i)
{
    const auto& p = params[(size_t) i];
    const int v = clampNatural (i, proc.link.wanted[(size_t) i].load());
    const auto sep = T (" · ");
    juce::String s = juce::String (p.section) + sep + p.label + ": " + formatNatural (i, v);
    s << "      CC " << p.cc << " = " << ccValueFor (i, v);
    if (! p.verified)
        s << T ("   ⚠ unverified on the device: ") << T (p.note);
    showHint (s);
}

// ---------------------------------------------------------------- Timer

void FotonJX3PEditor::timerCallback()
{
    // Preset name with modified asterisk
    const bool mod = proc.isModified();
    const auto name = proc.getPresetName();
    if (mod != lastModified || name != lastPresetName || presetButton.getButtonText().isEmpty())
    {
        lastModified = mod;
        lastPresetName = name;
        presetButton.setButtonText (name + (mod ? " *" : ""));
    }

    const int sent = proc.link.getSentCount(), cc = proc.link.getLastCc();
    if (sent != lastSent || cc != lastCc)
    {
        lastSent = sent;
        lastCc = cc;
        content.repaint (0, designH - footH, designW, footH);                                        // Footer
        content.repaint (juce::Rectangle<int> (24, 24).withCentre ({ portBox.getX() - 16, topH / 2 })); // status dot
    }

    static int tick = 0;
    if (++tick % 20 == 0)   // ~1 s: rescan ports (interfaces plugged/unplugged)
        refreshPorts (false);
}

// ---------------------------------------------------------------- MIDI output

void FotonJX3PEditor::refreshPorts (bool force)
{
    const auto devices = juce::MidiOutput::getAvailableDevices();
    if (! force && devices == lastDevices)
        return;
    lastDevices = devices;

    // wanted port came back? -> open it
    if (! force && proc.getOutput() == FotonJX3PProcessor::Output::directPort && ! proc.link.isOpen())
        for (const auto& d : devices)
            if (d.identifier == proc.getWantedPortId())
                proc.selectPort (d.identifier);

    portBox.clear (juce::dontSendNotification);
    portIds.clear();
    portBox.addSectionHeading ("Directly to the JX-3P (recommended)");
    bool wantedListed = false;
    for (const auto& d : devices)
    {
        portIds.add (d.identifier);
        const bool suggested = d.identifier == proc.getSuggestedPortId() && proc.getWantedPortId().isEmpty();
        portBox.addItem (d.name + (suggested ? "  (last used)" : juce::String()), portIds.size());
        wantedListed |= d.identifier == proc.getWantedPortId();
    }
    if (! wantedListed && proc.getWantedPortId().isNotEmpty())
    {
        portIds.add (proc.getWantedPortId());
        portBox.addItem (proc.getWantedPortName().isNotEmpty() ? proc.getWantedPortName() + " (not connected)" : "Saved port (not connected)",
                         portIds.size());
    }
    portBox.addSeparator();
    portBox.addItem ("Host MIDI out (route in the DAW)", idHost);
    portBox.addItem ("No output", idNone);

    if (proc.getOutput() == FotonJX3PProcessor::Output::hostMidiOut)
        portBox.setSelectedId (idHost, juce::dontSendNotification);
    else if (const int k = portIds.indexOf (proc.getWantedPortId()); k >= 0 && proc.getWantedPortId().isNotEmpty())
        portBox.setSelectedId (k + 1, juce::dontSendNotification);
    else
        portBox.setSelectedId (0, juce::dontSendNotification);
    content.repaint();
}

void FotonJX3PEditor::portChosen()
{
    const int id = portBox.getSelectedId();
    if (id == idHost)
    {
        proc.setOutput (FotonJX3PProcessor::Output::hostMidiOut);
        showHint ("Output via the plugin's MIDI out: route it to the JX-3P in the DAW (e.g. Bitwig HW Instrument)");
    }
    else if (id == idNone)
    {
        proc.setOutput (FotonJX3PProcessor::Output::directPort);
        proc.selectPort ({});
        showHint ("No MIDI output");
    }
    else if (id >= 1 && id <= portIds.size())
    {
        proc.setOutput (FotonJX3PProcessor::Output::directPort);
        proc.selectPort (portIds[id - 1]);
        showHint (proc.link.isOpen() ? "Connected to " + proc.link.getPortName() + " - sending all 32 values"
                                     : juce::String ("Could not open the port"));
    }
    content.repaint();
}

// ---------------------------------------------------------------- Presets

void FotonJX3PEditor::stepPreset (int delta)
{
    const auto files = proc.presets.list();
    if (files.isEmpty())
    {
        showHint ("No presets saved yet. Write saves the current sound.");
        return;
    }
    int k = files.indexOf (proc.getPresetFile());
    k = k < 0 ? (delta > 0 ? 0 : files.size() - 1) : (k + delta + files.size()) % files.size();
    juce::String name;
    if (auto patch = PresetManager::load (files[k], &name))
    {
        proc.applyPatch (*patch, name, files[k]);
        showHint ("Preset loaded: " + name + " - sent to the JX-3P");
    }
}

void FotonJX3PEditor::showPresetMenu()
{
    juce::PopupMenu m;
    const auto files = proc.presets.list();
    m.addSectionHeader ("Presets");
    if (files.isEmpty())
        m.addItem (1, "(none saved yet)", false);
    for (int k = 0; k < files.size(); ++k)
        m.addItem (100 + k, files[k].getFileNameWithoutExtension(), true, files[k] == proc.getPresetFile());
    m.addSeparator();
    m.addItem (2, "Save (Write)...");
    m.addItem (3, "Init");
    m.addItem (4, "Import (.jx3p, .mid)...");
    m.addItem (5, "Export as MIDI file (.mid)...");
    m.addItem (6, "Delete preset...", proc.getPresetFile().existsAsFile());
   #if JUCE_MAC
    m.addItem (7, "Show preset folder in Finder");
   #else
    m.addItem (7, "Show preset folder");
   #endif
    m.addSeparator();
    m.addItem (8, "Send all values (Manual)");
    m.addSeparator();
    m.addItem (9, "FotonJX3P v" JucePlugin_VersionString, false);   // version info only: disabled, ID 9 is not handled below

    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&presetButton), [this, files] (int r)
    {
        if (r >= 100 && r - 100 < files.size())
        {
            juce::String name;
            if (auto patch = PresetManager::load (files[r - 100], &name))
            {
                proc.applyPatch (*patch, name, files[r - 100]);
                showHint ("Preset loaded: " + name);
            }
        }
        else if (r == 2) writePreset();
        else if (r == 3) { proc.loadInit(); showHint ("Init sound sent"); }
        else if (r == 4) importFile();
        else if (r == 5) exportMidi();
        else if (r == 6) deleteCurrentPreset();
        else if (r == 7) { proc.presets.getFolder().createDirectory(); proc.presets.getFolder().revealToUser(); }
        else if (r == 8) panel.onManual();
    });
}

void FotonJX3PEditor::writePreset()
{
    panel.writeButton().setBlinking (true);
    alert = std::make_unique<juce::AlertWindow> ("Save preset",
                                                 "Preset name (stored in the plugin, not in the JX-3P).\n"
                                                 "A sound only reaches the JX-3P's memory through its own Write button.",
                                                 juce::MessageBoxIconType::NoIcon, this);
    alert->setLookAndFeel (&look);
    alert->addTextEditor ("name", proc.getPresetName() == "Init" ? juce::String() : proc.getPresetName(), "Name:");
    alert->addButton ("Save", 1, juce::KeyPress (juce::KeyPress::returnKey));
    alert->addButton ("Cancel", 0, juce::KeyPress (juce::KeyPress::escapeKey));
    alert->enterModalState (true, juce::ModalCallbackFunction::create ([this] (int r)
    {
        panel.writeButton().setBlinking (false);
        const auto name = alert != nullptr ? alert->getTextEditorContents ("name").trim() : juce::String();
        alert.reset();
        if (r != 1)
            return;
        if (name.isEmpty())
        {
            showHint ("Not saved: name is missing");
            return;
        }
        const auto file = proc.presets.fileForName (name);
        const auto doSave = [this, name]
        {
            if (proc.savePreset (name))
            {
                panel.writeButton().flash (400);
                showHint ("Saved: " + proc.getPresetFile().getFullPathName());
            }
            else
                showHint ("Saving failed");
        };
        if (file.existsAsFile() && file != proc.getPresetFile())
        {
            juce::AlertWindow::showAsync (juce::MessageBoxOptions()
                                              .withTitle ("Replace preset?")
                                              .withMessage ("\"" + name + "\" already exists. Replace it?")
                                              .withButton ("Replace")
                                              .withButton ("Cancel")
                                              .withAssociatedComponent (this),
                                          [doSave] (int b) { if (b == 1) doSave(); });
        }
        else
            doSave();
    }), false);
}

void FotonJX3PEditor::importFile()
{
    chooser = std::make_unique<juce::FileChooser> ("Import preset", juce::File(), "*.jx3p;*.mid;*.midi");
    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles, [this] (const juce::FileChooser& fc)
    {
        const auto f = fc.getResult();
        if (! f.existsAsFile())
            return;
        if (f.hasFileExtension ("jx3p"))
        {
            juce::String name;
            if (auto patch = PresetManager::load (f, &name))
            {
                proc.applyPatch (*patch, name, {});
                showHint ("Imported: " + name + " (use Write to save it to the preset folder)");
            }
            else
                showHint ("Not a valid .jx3p file");
            return;
        }
        auto patch = proc.getPatch();
        const int found = PresetManager::importMidiFile (f, patch);
        if (found == 0)
        {
            showHint ("The MIDI file contains none of the mod's parameter CCs");
            return;
        }
        proc.applyPatch (patch, f.getFileNameWithoutExtension(), {});
        showHint ("Imported: " + juce::String (found) + " of 32 parameters from " + f.getFileName());
    });
}

void FotonJX3PEditor::exportMidi()
{
    chooser = std::make_unique<juce::FileChooser> ("Export as MIDI file",
                                                   juce::File::getSpecialLocation (juce::File::userDocumentsDirectory)
                                                       .getChildFile (juce::File::createLegalFileName (proc.getPresetName()) + ".mid"),
                                                   "*.mid");
    chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::warnAboutOverwriting, [this] (const juce::FileChooser& fc)
    {
        auto f = fc.getResult();
        if (f == juce::File())
            return;
        if (! f.hasFileExtension ("mid"))
            f = f.withFileExtension ("mid");
        showHint (PresetManager::exportMidiFile (f, proc.getPatch(), proc.link.getChannel())
                      ? "Exported: " + f.getFullPathName()
                      : "Export failed");
    });
}

void FotonJX3PEditor::deleteCurrentPreset()
{
    const auto f = proc.getPresetFile();
    if (! f.existsAsFile())
        return;
    juce::AlertWindow::showAsync (juce::MessageBoxOptions()
                                      .withTitle ("Delete preset?")
                                      .withMessage ("\"" + f.getFileNameWithoutExtension()
                                                   #if JUCE_WINDOWS
                                                    + "\" will be moved to the Recycle Bin.")
                                                   #else
                                                    + "\" will be moved to the Trash.")
                                                   #endif
                                      .withButton ("Delete")
                                      .withButton ("Cancel")
                                      .withAssociatedComponent (this),
                                  [this, f] (int b)
                                  {
                                      if (b == 1 && f.moveToTrash())
                                          showHint ("Deleted: " + f.getFileNameWithoutExtension());
                                  });
}
