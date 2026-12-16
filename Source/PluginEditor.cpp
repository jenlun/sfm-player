#include "PluginEditor.h"
#include "StandaloneMidi.h"

namespace
{
    constexpr const char* padKeys = "zxcvasdfqwer1234";   // pad 1 = bottom-left, like an MPC

    juce::String noteName (int note)
    {
        return juce::MidiMessage::getMidiNoteName (note, true, true, 3);
    }
}

namespace ui
{
//==============================================================================
juce::Colour familyColour (sfm::Family f)
{
    switch (f)
    {
        case sfm::Family::Kick:   return juce::Colour (0xffff6a48);
        case sfm::Family::Snare:  return juce::Colour (0xffffb340);
        case sfm::Family::Clap:   return juce::Colour (0xfff5d44a);
        case sfm::Family::Rim:    return juce::Colour (0xffc3e05c);
        case sfm::Family::Tom:    return juce::Colour (0xff5fd38d);
        case sfm::Family::HiHat:  return juce::Colour (0xff45c8e6);
        case sfm::Family::Cymbal: return juce::Colour (0xff6b95ff);
        case sfm::Family::Perc:   return juce::Colour (0xffb784ff);
        case sfm::Family::FX:     return juce::Colour (0xffff63a8);
        case sfm::Family::Other:  break;
    }
    return juce::Colour (0xffa0a6ae);
}

juce::Font font (float height, bool bold)
{
    return juce::Font (juce::FontOptions (height, bold ? juce::Font::bold : juce::Font::plain));
}

//==============================================================================
LookAndFeel::LookAndFeel()
{
    using namespace colours;
    setColourScheme ({ background, panel, raised, outline, text, accent, juce::Colours::black, accent, text });

    setColour (juce::ResizableWindow::backgroundColourId, background);
    setColour (juce::ListBox::backgroundColourId, juce::Colours::transparentBlack);
    setColour (juce::ListBox::outlineColourId, juce::Colours::transparentBlack);
    setColour (juce::TextEditor::backgroundColourId, raised);
    setColour (juce::TextEditor::outlineColourId, outline);
    setColour (juce::TextEditor::focusedOutlineColourId, accent.withAlpha (0.7f));
    setColour (juce::TextEditor::textColourId, text);
    setColour (juce::TextEditor::highlightColourId, accent.withAlpha (0.35f));
    setColour (juce::CaretComponent::caretColourId, accent);
    setColour (juce::TextButton::buttonColourId, raised);
    setColour (juce::TextButton::buttonOnColourId, accent);
    setColour (juce::TextButton::textColourOffId, text);
    setColour (juce::ComboBox::backgroundColourId, raised);
    setColour (juce::ComboBox::outlineColourId, outline);
    setColour (juce::ComboBox::textColourId, text);
    setColour (juce::ComboBox::arrowColourId, dim);
    setColour (juce::PopupMenu::backgroundColourId, raised);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, accent);
    setColour (juce::PopupMenu::highlightedTextColourId, juce::Colours::black);
    setColour (juce::Slider::rotarySliderFillColourId, accent);
    setColour (juce::Slider::rotarySliderOutlineColourId, outline);
    setColour (juce::Slider::textBoxTextColourId, dim);
    setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    setColour (juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);
    setColour (juce::Slider::textBoxHighlightColourId, accent.withAlpha (0.35f));
    setColour (juce::ScrollBar::thumbColourId, outline);
    setColour (juce::TooltipWindow::backgroundColourId, raised);
    setColour (juce::TooltipWindow::textColourId, text);
    setColour (juce::TooltipWindow::outlineColourId, outline);
    setColour (juce::Label::textColourId, text);
}

void LookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos,
                                    float startAngle, float endAngle, juce::Slider& slider)
{
    const auto bounds = juce::Rectangle<int> (x, y, w, h).toFloat().reduced (3.0f);
    const float radius = juce::jmin (bounds.getWidth(), bounds.getHeight()) * 0.5f;
    const auto centre = bounds.getCentre();
    const float trackWidth = 3.0f;
    const float arcRadius = radius - trackWidth * 0.5f;
    const float angle = startAngle + pos * (endAngle - startAngle);
    const bool bipolar = slider.getProperties()["bipolar"];
    const auto fill = slider.findColour (juce::Slider::rotarySliderFillColourId)
                          .withMultipliedAlpha (slider.isEnabled() ? 1.0f : 0.3f);

    juce::Path track;
    track.addCentredArc (centre.x, centre.y, arcRadius, arcRadius, 0.0f, startAngle, endAngle, true);
    g.setColour (colours::outline);
    g.strokePath (track, juce::PathStrokeType (trackWidth, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    const float from = bipolar ? (startAngle + endAngle) * 0.5f : startAngle;
    if (std::abs (angle - from) > 0.01f)
    {
        juce::Path value;
        value.addCentredArc (centre.x, centre.y, arcRadius, arcRadius, 0.0f, juce::jmin (from, angle), juce::jmax (from, angle), true);
        g.setColour (fill);
        g.strokePath (value, juce::PathStrokeType (trackWidth, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }

    const float knobRadius = radius - 7.0f;
    g.setColour (colours::raised);
    g.fillEllipse (juce::Rectangle<float> (knobRadius * 2.0f, knobRadius * 2.0f).withCentre (centre));

    const auto tip = centre.getPointOnCircumference (knobRadius - 3.0f, angle);
    const auto base = centre.getPointOnCircumference (knobRadius * 0.35f, angle);
    g.setColour (colours::text);
    g.drawLine ({ base, tip }, 2.0f);
}

void LookAndFeel::drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour& base, bool over, bool down)
{
    auto r = b.getLocalBounds().toFloat().reduced (0.5f);
    auto c = b.getToggleState() ? colours::accent : base;
    if (down)      c = c.brighter (0.15f);
    else if (over) c = c.brighter (0.07f);
    g.setColour (c);
    g.fillRoundedRectangle (r, 6.0f);
    g.setColour (colours::outline);
    g.drawRoundedRectangle (r, 6.0f, 1.0f);
}

juce::Label* LookAndFeel::createSliderTextBox (juce::Slider& s)
{
    auto* l = LookAndFeel_V4::createSliderTextBox (s);
    l->setFont (font (11.5f));
    l->setJustificationType (juce::Justification::centred);
    return l;
}

void LookAndFeel::drawComboBox (juce::Graphics& g, int w, int h, bool, int, int, int, int, juce::ComboBox& box)
{
    auto r = juce::Rectangle<int> (w, h).toFloat().reduced (0.5f);
    g.setColour (box.findColour (juce::ComboBox::backgroundColourId).brighter (box.isMouseOver (true) ? 0.07f : 0.0f));
    g.fillRoundedRectangle (r, 6.0f);
    g.setColour (colours::outline);
    g.drawRoundedRectangle (r, 6.0f, 1.0f);

    juce::Path arrow;
    const float ax = (float) w - 14.0f, ay = (float) h * 0.5f;
    arrow.startNewSubPath (ax - 4.0f, ay - 2.0f);
    arrow.lineTo (ax, ay + 2.0f);
    arrow.lineTo (ax + 4.0f, ay - 2.0f);
    g.setColour (colours::dim);
    g.strokePath (arrow, juce::PathStrokeType (1.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
}

//==============================================================================
Pad::Pad (int i) : index (i)
{
    setRepaintsOnMouseActivity (true);
}

void Pad::setSample (const sfm::PadSample* s, const juce::String& note, const juce::String& key)
{
    sample = s;
    noteName = note;
    keyHint = key;
    setTooltip (s != nullptr ? s->file.getFullPathName() + "\n\nClick to play, drag to copy the file into your DAW or Finder." : juce::String());
    repaint();
}

void Pad::setSelected (bool s)
{
    if (s != selected) { selected = s; repaint(); }
}

void Pad::hit (float velocity)
{
    flash = 0.35f + 0.65f * velocity;
    repaint();
}

bool Pad::decayFlash()
{
    if (flash <= 0.0f)
        return false;
    flash = flash < 0.03f ? 0.0f : flash * 0.8f;
    repaint();
    return true;
}

void Pad::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat().reduced (1.0f);
    const float corner = 10.0f;

    if (sample == nullptr)
    {
        g.setColour (colours::panel);
        g.fillRoundedRectangle (r, corner);
        g.setColour (colours::outline);
        g.drawRoundedRectangle (r, corner, 1.0f);
        g.setColour (colours::faint);
        g.setFont (font (12.0f));
        g.drawText ("empty", r, juce::Justification::centred);
        return;
    }

    const auto fc = familyColour (sample->family);
    auto bg = colours::raised.interpolatedWith (fc, 0.10f);
    if (isMouseOver())
        bg = bg.brighter (0.06f);
    bg = bg.interpolatedWith (fc, flash * 0.85f);

    g.setColour (bg);
    g.fillRoundedRectangle (r, corner);

    // colour strip along the bottom edge
    g.setColour (fc.withAlpha (0.9f));
    g.fillRoundedRectangle (r.removeFromBottom (4.0f).reduced (corner * 0.6f, 0.0f).translated (0.0f, -3.0f), 2.0f);
    r = getLocalBounds().toFloat().reduced (1.0f);

    g.setColour (selected ? colours::text.withAlpha (0.85f) : colours::outline);
    g.drawRoundedRectangle (r, corner, selected ? 2.0f : 1.0f);

    const bool lit = flash > 0.4f;
    auto content = r.reduced (12.0f, 10.0f);
    auto top = content.removeFromTop (24.0f);

    g.setColour (lit ? juce::Colours::black.withAlpha (0.85f) : fc);
    g.setFont (font (20.0f, true));
    g.drawText (sample->code, top, juce::Justification::centredLeft, false);

    g.setColour (lit ? juce::Colours::black.withAlpha (0.6f) : colours::dim);
    g.setFont (font (11.0f));
    g.drawText (noteName, top, juce::Justification::topRight, false);

    content.removeFromBottom (6.0f);
    auto bottom = content.removeFromBottom (juce::jmin (34.0f, content.getHeight()));
    g.setColour (lit ? juce::Colours::black.withAlpha (0.8f) : colours::text.withAlpha (0.85f));
    if (keyHint.isNotEmpty())
    {
        auto cap = bottom.removeFromRight (18.0f).removeFromBottom (18.0f);
        bottom.removeFromRight (6.0f);
        g.setColour (lit ? juce::Colours::black.withAlpha (0.35f) : colours::faint);
        g.drawRoundedRectangle (cap.reduced (0.5f), 4.0f, 1.0f);
        g.setFont (font (10.0f, true));
        g.drawText (keyHint.toUpperCase(), cap, juce::Justification::centred, false);
    }

    g.setColour (lit ? juce::Colours::black.withAlpha (0.8f) : colours::text.withAlpha (0.85f));
    g.setFont (font (12.0f));
    g.drawFittedText (sample->name, bottom.toNearestInt(), juce::Justification::bottomLeft, 2, 0.9f);
}

void Pad::mouseDown (const juce::MouseEvent& e)
{
    dragged = false;
    if (onPress != nullptr && ! e.mods.isPopupMenu())
        onPress (index, 0.85f);
}

void Pad::mouseDrag (const juce::MouseEvent& e)
{
    if (! dragged && sample != nullptr && e.getDistanceFromDragStart() > 8)
    {
        dragged = true;
        juce::DragAndDropContainer::performExternalDragDropOfFiles ({ sample->file.getFullPathName() }, false, this);
    }
}

//==============================================================================
void Waveform::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    g.setColour (colours::background);
    g.fillRoundedRectangle (r, 6.0f);

    if (sample == nullptr || sample->peaks.empty())
        return;

    const auto fc = familyColour (sample->family);
    const auto inner = r.reduced (6.0f, 8.0f);
    const float mid = inner.getCentreY();
    const float half = inner.getHeight() * 0.5f;
    const int bins = (int) sample->peaks.size();
    const float stop = decay < 0.995f ? juce::jmax (0.002f, decay * decay) : 1.0f;

    g.setColour (colours::outline);
    g.drawHorizontalLine ((int) mid, inner.getX(), inner.getRight());

    const float barW = inner.getWidth() / (float) bins;
    for (int i = 0; i < bins; ++i)
    {
        const float x = (float) i / (float) bins;
        float p = std::sqrt (sample->peaks[(size_t) i]);   // sqrt makes quiet tails visible
        juce::Colour c = fc;
        if (x > stop)
        {
            c = colours::faint.withAlpha (0.5f);
        }
        else if (stop < 1.0f)
        {
            p *= std::sqrt (std::pow (0.001f, x / stop));
        }
        const float hh = juce::jmax (0.5f, p * half);
        g.setColour (c);
        g.fillRect (inner.getX() + i * barW, mid - hh, juce::jmax (1.0f, barW - 0.5f), hh * 2.0f);
    }

    if (stop < 1.0f)
    {
        const float sx = inner.getX() + stop * inner.getWidth();
        g.setColour (colours::text.withAlpha (0.5f));
        g.drawVerticalLine ((int) sx, inner.getY(), inner.getBottom());
    }
}

//==============================================================================
Knob::Knob (const juce::String& c, bool bipolar) : caption (c)
{
    slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 70, 16);
    slider.getProperties().set ("bipolar", bipolar);
    slider.setDoubleClickReturnValue (true, 0.0);
    slider.setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    slider.setColour (juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);
    slider.setColour (juce::Slider::textBoxTextColourId, colours::dim);
    addAndMakeVisible (slider);
}

void Knob::resized()
{
    slider.setBounds (getLocalBounds().withTrimmedTop (16));
}

void Knob::paint (juce::Graphics& g)
{
    g.setColour (colours::dim);
    g.setFont (font (10.5f, true));
    g.drawText (caption, getLocalBounds().removeFromTop (14), juce::Justification::centred);
}

//==============================================================================
void MidiLight::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    auto dot = r.removeFromLeft (r.getHeight()).reduced (r.getHeight() * 0.3f);
    g.setColour (colours::outline);
    g.fillEllipse (dot);
    if (level > 0.0f)
    {
        g.setColour (colours::accent.withAlpha (level));
        g.fillEllipse (dot.expanded (1.0f));
    }
    g.setColour (colours::dim);
    g.setFont (font (11.0f, true));
    g.drawText ("MIDI", r.withTrimmedLeft (2.0f), juce::Justification::centredLeft);
}

//==============================================================================
Browser::Browser (SFMPlayerProcessor& p) : processor (p)
{
    filter.setTextToShowWhenEmpty ("Filter packs", colours::faint);
    filter.setFont (font (13.0f));
    filter.setIndents (8, 6);
    filter.onTextChange = [this] { refresh(); };
    filter.onEscapeKey = [this] { filter.clear(); refresh(); kitList.grabKeyboardFocus(); };
    filter.onReturnKey = [this] { kitList.grabKeyboardFocus(); };
    addAndMakeVisible (filter);

    for (auto* list : { &packList, &kitList })
    {
        list->setRowHeight (28);
        list->setColour (juce::ListBox::backgroundColourId, juce::Colours::transparentBlack);
        addAndMakeVisible (list);
    }

    chooseButton.onClick = [this] { if (onChooseFolder) onChooseFolder(); };
    addChildComponent (chooseButton);
}

const sfm::Pack* Browser::shownPackPtr() const
{
    auto& packs = processor.getLibrary().getPacks();
    return shownPack >= 0 && shownPack < (int) packs.size() ? &packs[(size_t) shownPack] : nullptr;
}

void Browser::refresh()
{
    const juce::ScopedValueSetter<bool> guard (syncing, true);
    auto& lib = processor.getLibrary();
    auto& packs = lib.getPacks();

    visiblePacks.clear();
    const auto f = filter.getText().trim();
    for (int i = 0; i < (int) packs.size(); ++i)
        if (f.isEmpty() || packs[(size_t) i].name.containsIgnoreCase (f))
            visiblePacks.push_back (i);

    auto kit = processor.getKit();
    const auto [kp, kk] = kit != nullptr ? lib.find (kit->folder) : std::pair<int, int> { -1, -1 };

    // keep showing the same pack, otherwise the pack of the loaded kit, otherwise the first visible one
    int pack = shownPack;
    if (std::find (visiblePacks.begin(), visiblePacks.end(), pack) == visiblePacks.end() || pack >= (int) packs.size())
        pack = std::find (visiblePacks.begin(), visiblePacks.end(), kp) != visiblePacks.end() ? kp
             : (visiblePacks.empty() ? -1 : visiblePacks.front());
    if (kp >= 0 && std::find (visiblePacks.begin(), visiblePacks.end(), kp) != visiblePacks.end() && kp != shownPack)
        pack = kp;

    packList.updateContent();
    shownPack = pack;
    const auto it = std::find (visiblePacks.begin(), visiblePacks.end(), pack);
    if (it != visiblePacks.end())
    {
        packList.selectRow ((int) (it - visiblePacks.begin()), true, true);
    }
    else
        packList.deselectAllRows();

    kitList.updateContent();
    if (kp == shownPack && kk >= 0)
        kitList.selectRow (kk, false, true);
    else
        kitList.deselectAllRows();

    chooseButton.setVisible (lib.isEmpty());
    packList.repaint();
    kitList.repaint();
    repaint();
}

void Browser::showPack (int packIndex)
{
    if (packIndex == shownPack)
        return;
    shownPack = packIndex;

    const juce::ScopedValueSetter<bool> guard (syncing, true);
    kitList.updateContent();
    kitList.deselectAllRows();
    if (auto kit = processor.getKit())
    {
        auto [p, k] = processor.getLibrary().find (kit->folder);
        if (p == shownPack)
            kitList.selectRow (k, false, true);
    }
    kitList.scrollToEnsureRowIsOnscreen (juce::jmax (0, kitList.getSelectedRow()));
    kitList.repaint();
}

int Browser::PackModel::getNumRows()     { return (int) owner.visiblePacks.size(); }

void Browser::PackModel::paintListBoxItem (int row, juce::Graphics& g, int w, int h, bool selected)
{
    if (row < 0 || row >= getNumRows())
        return;
    auto& pack = owner.processor.getLibrary().getPacks()[(size_t) owner.visiblePacks[(size_t) row]];
    auto r = juce::Rectangle<int> (w, h).reduced (4, 1);
    if (selected)
    {
        g.setColour (colours::raised);
        g.fillRoundedRectangle (r.toFloat(), 5.0f);
    }
    g.setColour (selected ? colours::text : colours::dim);
    g.setFont (font (13.0f, selected));
    g.drawText (pack.name, r.reduced (10, 0), juce::Justification::centredLeft, true);
    g.setColour (colours::faint);
    g.setFont (font (11.0f));
    g.drawText (juce::String ((int) pack.kits.size()), r.reduced (10, 0), juce::Justification::centredRight);
}

void Browser::PackModel::selectedRowsChanged (int row)
{
    if (row >= 0 && row < getNumRows())
        owner.showPack (owner.visiblePacks[(size_t) row]);
}

int Browser::KitModel::getNumRows()
{
    auto* p = owner.shownPackPtr();
    return p != nullptr ? (int) p->kits.size() : 0;
}

void Browser::KitModel::paintListBoxItem (int row, juce::Graphics& g, int w, int h, bool selected)
{
    auto* p = owner.shownPackPtr();
    if (p == nullptr || row < 0 || row >= (int) p->kits.size())
        return;
    auto& kit = p->kits[(size_t) row];
    auto r = juce::Rectangle<int> (w, h).reduced (4, 1);
    if (selected)
    {
        g.setColour (colours::accent.withAlpha (0.16f));
        g.fillRoundedRectangle (r.toFloat(), 5.0f);
        g.setColour (colours::accent);
        g.fillRoundedRectangle (r.toFloat().removeFromLeft (3.0f).reduced (0.0f, 6.0f), 1.5f);
    }
    auto t = r.reduced (10, 0);
    g.setColour (selected ? colours::accent : colours::faint);
    g.setFont (font (11.0f));
    g.drawText (juce::String (kit.number > 0 ? kit.number : row + 1).paddedLeft ('0', 2), t.removeFromLeft (24), juce::Justification::centredLeft);
    g.setColour (selected ? colours::text : colours::text.withAlpha (0.8f));
    g.setFont (font (13.0f, selected));
    g.drawText (kit.name, t, juce::Justification::centredLeft, true);
}

void Browser::KitModel::selectedRowsChanged (int row)
{
    if (owner.syncing)
        return;
    if (auto* p = owner.shownPackPtr(); p != nullptr && row >= 0 && row < (int) p->kits.size())
    {
        auto current = owner.processor.getKit();
        if (current == nullptr || current->folder != p->kits[(size_t) row].folder)
            owner.processor.loadKit (p->kits[(size_t) row]);
    }
}

void Browser::KitModel::listBoxItemClicked (int row, const juce::MouseEvent&)
{
    selectedRowsChanged (row);
}

void Browser::paint (juce::Graphics& g)
{
    g.setColour (colours::panel);
    g.fillRoundedRectangle (getLocalBounds().toFloat(), 10.0f);

    g.setFont (font (10.5f, true));
    g.setColour (colours::dim);
    g.drawText ("PACKS", packHeader, juce::Justification::centredLeft);
    g.drawText ("KITS", kitHeader, juce::Justification::centredLeft);

    g.setColour (colours::outline);
    g.drawHorizontalLine (kitHeader.getY() - 6, (float) packHeader.getX(), (float) packHeader.getRight());

    if (processor.getLibrary().isEmpty())
    {
        g.setColour (colours::dim);
        g.setFont (font (13.0f));
        auto r = kitList.getBounds().withTrimmedBottom (kitList.getHeight() / 2);
        g.drawFittedText (processor.getLibrary().getRoot() == juce::File()
                              ? "Point SFM Player at the folder that holds your Samples From Mars packs."
                              : "No kits found in that folder.\nPacks need a WAV/...Kits/<kit> folder.",
                          r.reduced (16, 0), juce::Justification::centredBottom, 4);
    }
}

void Browser::resized()
{
    auto r = getLocalBounds().reduced (10, 12);
    filter.setBounds (r.removeFromTop (30));
    r.removeFromTop (10);
    packHeader = r.removeFromTop (18).withTrimmedLeft (6);
    const int packHeight = juce::jlimit (90, r.getHeight() / 2, (int) processor.getLibrary().getPacks().size() * 28 + 8);
    packList.setBounds (r.removeFromTop (packHeight));
    r.removeFromTop (12);
    kitHeader = r.removeFromTop (18).withTrimmedLeft (6);
    kitList.setBounds (r);
    chooseButton.setBounds (kitList.getBounds().withSizeKeepingCentre (200, 32).translated (0, 24));
}
} // namespace ui

//==============================================================================
SFMPlayerEditor::SFMPlayerEditor (SFMPlayerProcessor& p)
    : AudioProcessorEditor (p), processor (p), browser (p)
{
    setLookAndFeel (&lookAndFeel);

    addAndMakeVisible (browser);
    browser.onChooseFolder = [this] { chooseLibraryFolder(); };

    for (int i = 0; i < sfm::numPads; ++i)
    {
        pads[(size_t) i] = std::make_unique<ui::Pad> (i);
        pads[(size_t) i]->onPress = [this] (int pad, float vel)
        {
            processor.triggerPad (pad, vel);
            selectPad (pad);
        };
        addAndMakeVisible (*pads[(size_t) i]);
    }

    libraryButton.onClick = [this] { showLibraryMenu(); };
    libraryButton.setTooltip ("Sample library folder");
    prevKit.onClick = [this] { processor.stepKit (-1); };
    nextKit.onClick = [this] { processor.stepKit (1); };
    prevKit.setTooltip ("Previous kit  [");
    nextKit.setTooltip ("Next kit  ]");
    for (auto* b : { &libraryButton, &prevKit, &nextKit })
        addAndMakeVisible (b);

    if (standalone::isStandalone())
    {
        audioButton.onClick = [] { standalone::showAudioSettings(); };
        audioButton.setTooltip ("Audio output and MIDI input settings");
        addAndMakeVisible (audioButton);
    }

    addAndMakeVisible (midiLight);

    channelBox.addItem ("Omni", 1);
    for (int ch = 1; ch <= 16; ++ch)
        channelBox.addItem ("Ch " + juce::String (ch), ch + 1);
    channelBox.setSelectedId (processor.getMidiChannel() + 1, juce::dontSendNotification);
    channelBox.onChange = [this] { processor.setMidiChannel (channelBox.getSelectedId() - 1); };
    channelBox.setTooltip ("MIDI channel");
    addAndMakeVisible (channelBox);

    for (int n = 0; n <= 127 - sfm::numPads + 1; ++n)
        baseNoteBox.addItem ("Pad 1 = " + noteName (n) + "  (" + juce::String (n) + ")", n + 1);
    baseNoteBox.setSelectedId (processor.getBaseNote() + 1, juce::dontSendNotification);
    baseNoteBox.onChange = [this] { processor.setBaseNote (baseNoteBox.getSelectedId() - 1); };
    baseNoteBox.setTooltip ("MIDI note of pad 1; pads 2-16 follow chromatically. 36 (C1) suits most pad controllers, 60 matches the SFZ/Kontakt mapping.");
    addAndMakeVisible (baseNoteBox);

    waveform.onClick = [this] { processor.triggerPad (selectedPad, 0.85f); };
    addAndMakeVisible (waveform);
    for (auto* k : { &level, &pan, &tune, &decay, &velSens, &master })
        addAndMakeVisible (k);

    chokeBox.addItemList ({ "Off", "1", "2", "3", "4" }, 1);
    chokeBox.setTooltip ("Pads in the same choke group cut each other off (hats are in group 1 by default)");
    addAndMakeVisible (chokeBox);

    auto& apvts = processor.getParameters();
    velAtt = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (apvts, "velsens", velSens.slider);
    masterAtt = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (apvts, "master", master.slider);
    velSens.slider.setDoubleClickReturnValue (true, 0.5);
    master.slider.setDoubleClickReturnValue (true, -6.0);
    decay.slider.setDoubleClickReturnValue (true, 1.0);

    setWantsKeyboardFocus (true);
    setResizable (true, true);
    setResizeLimits (860, 580, 1800, 1200);
    setSize (1080, 700);

    processor.addChangeListener (this);
    refreshKit();
    selectPad (0);
    startTimerHz (30);

    // Dev aid: SFM_SNAPSHOT=/path/file.png renders the UI to a PNG shortly after opening.
    if (auto snap = juce::SystemStats::getEnvironmentVariable ("SFM_SNAPSHOT", {}); snap.isNotEmpty())
        juce::Timer::callAfterDelay (1500, [safe = juce::Component::SafePointer<SFMPlayerEditor> (this), snap]
        {
            if (safe == nullptr) return;
            safe->processor.triggerPad (0, 1.0f);
            safe->processor.triggerPad (6, 0.6f);
            juce::Timer::callAfterDelay (60, [safe, snap]
            {
                if (safe == nullptr) return;
                auto img = safe->createComponentSnapshot (safe->getLocalBounds(), true, 2.0f);
                juce::File (snap).deleteFile();
                juce::FileOutputStream out { juce::File (snap) };
                juce::PNGImageFormat().writeImageToStream (img, out);
            });
        });
}

SFMPlayerEditor::~SFMPlayerEditor()
{
    processor.removeChangeListener (this);
    setLookAndFeel (nullptr);
}

void SFMPlayerEditor::changeListenerCallback (juce::ChangeBroadcaster*)
{
    refreshKit();
}

void SFMPlayerEditor::refreshKit()
{
    kit = processor.getKit();
    const int base = processor.getBaseNote();

    for (int i = 0; i < sfm::numPads; ++i)
        pads[(size_t) i]->setSample (kit != nullptr ? kit->pads[(size_t) i].get() : nullptr,
                                     noteName (base + i), juce::String::charToString ((juce::juce_wchar) padKeys[i]));

    auto root = processor.getLibrary().getRoot();
    libraryButton.setButtonText (root == juce::File() ? "Choose library..." : root.getFileName());
    baseNoteBox.setSelectedId (base + 1, juce::dontSendNotification);
    channelBox.setSelectedId (processor.getMidiChannel() + 1, juce::dontSendNotification);

    browser.refresh();
    selectPad (selectedPad);
    resized();
    repaint();
}

void SFMPlayerEditor::selectPad (int pad)
{
    selectedPad = juce::jlimit (0, sfm::numPads - 1, pad);
    for (int i = 0; i < sfm::numPads; ++i)
        pads[(size_t) i]->setSelected (i == selectedPad);

    auto* s = kit != nullptr ? kit->pads[(size_t) selectedPad].get() : nullptr;
    const auto colour = s != nullptr ? ui::familyColour (s->family) : ui::colours::accent;
    for (auto* k : { &level, &pan, &tune, &decay })
        k->slider.setColour (juce::Slider::rotarySliderFillColourId, colour);

    // re-point the inspector knobs at the selected pad's parameters
    auto& apvts = processor.getParameters();
    using SA = juce::AudioProcessorValueTreeState::SliderAttachment;
    levelAtt = std::make_unique<SA> (apvts, SFMPlayerProcessor::padParamID (selectedPad, "level"), level.slider);
    panAtt   = std::make_unique<SA> (apvts, SFMPlayerProcessor::padParamID (selectedPad, "pan"), pan.slider);
    tuneAtt  = std::make_unique<SA> (apvts, SFMPlayerProcessor::padParamID (selectedPad, "tune"), tune.slider);
    decayAtt = std::make_unique<SA> (apvts, SFMPlayerProcessor::padParamID (selectedPad, "decay"), decay.slider);
    chokeAtt = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (
                   apvts, SFMPlayerProcessor::padParamID (selectedPad, "choke"), chokeBox);

    waveform.setSample (s);
    waveform.setDecay ((float) decay.slider.getValue());
    repaint (inspectorArea);
}

void SFMPlayerEditor::timerCallback()
{
    auto& act = processor.getActivity();
    for (int i = 0; i < sfm::numPads; ++i)
    {
        const auto h = act.hits[(size_t) i].load();
        if (h != lastHits[(size_t) i])
        {
            lastHits[(size_t) i] = h;
            pads[(size_t) i]->hit (act.velocity[(size_t) i].load());
        }
        else
        {
            pads[(size_t) i]->decayFlash();
        }
    }

    const auto m = act.midi.load();
    if (m != lastMidi) { lastMidi = m; midiLight.blink(); }
    else               midiLight.tick();

    waveform.setDecay ((float) decay.slider.getValue());

    // standalone: keep every MIDI input open, including devices plugged in later
    if (--midiPollCountdown <= 0)
    {
        midiPollCountdown = 60;
        if (standalone::isStandalone())
        {
            auto names = standalone::enableAllMidiInputs();
            midiLight.setTooltip (names.isEmpty() ? "No MIDI inputs found" : "Listening to: " + names.joinIntoString (", "));
        }
        else
        {
            midiLight.setTooltip ("MIDI from the host");
        }
    }
}

//==============================================================================
void SFMPlayerEditor::chooseLibraryFolder()
{
    chooser = std::make_unique<juce::FileChooser> ("Choose the folder with your Samples From Mars packs",
                                                   processor.getLibrary().getRoot());
    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectDirectories,
                          [this] (const juce::FileChooser& fc)
                          {
                              auto dir = fc.getResult();
                              if (dir.isDirectory())
                                  processor.setLibraryRoot (dir);
                          });
}

void SFMPlayerEditor::showLibraryMenu()
{
    juce::PopupMenu menu;
    auto root = processor.getLibrary().getRoot();
    if (root != juce::File())
        menu.addSectionHeader (root.getFullPathName());
    menu.addItem ("Choose folder...", [this] { chooseLibraryFolder(); });
    menu.addItem ("Rescan", root.isDirectory(), false, [this] { processor.rescanLibrary(); });
    if (auto k = processor.getKit())
        menu.addItem ("Show kit in Finder", [f = k->folder] { f.revealToUser(); });
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (libraryButton));
}

//==============================================================================
bool SFMPlayerEditor::keyPressed (const juce::KeyPress& key)
{
    if (browser.isTyping())
        return false;

    const auto c = juce::CharacterFunctions::toLowerCase (key.getTextCharacter());
    if (c == '[') { processor.stepKit (-1); return true; }
    if (c == ']') { processor.stepKit (1);  return true; }
    if (juce::String (padKeys).containsChar (c) && c != 0)
        return true;   // handled in keyStateChanged (no auto-repeat)
    return false;
}

bool SFMPlayerEditor::keyStateChanged (bool)
{
    if (browser.isTyping())
        return false;

    bool used = false;
    for (int i = 0; i < sfm::numPads; ++i)
    {
        const bool down = juce::KeyPress::isKeyCurrentlyDown (padKeys[i]);
        if (down && ! keyDown[(size_t) i])
        {
            processor.triggerPad (i, 0.85f);
            selectPad (i);
            used = true;
        }
        keyDown[(size_t) i] = down;
    }
    return used;
}

//==============================================================================
void SFMPlayerEditor::paint (juce::Graphics& g)
{
    using namespace ui;
    g.fillAll (colours::background);

    // wordmark
    auto bar = topBar.reduced (18, 0);
    g.setColour (colours::accent);
    g.fillEllipse (juce::Rectangle<float> (10.0f, 10.0f).withCentre ({ (float) bar.getX() + 5.0f, (float) bar.getCentreY() }));
    g.setColour (colours::text);
    g.setFont (font (15.0f, true));
    g.drawText ("SFM PLAYER", bar.withTrimmedLeft (18).removeFromLeft (120), juce::Justification::centredLeft);

    // current kit
    if (kit != nullptr)
    {
        auto t = kitTitleArea;
        g.setColour (colours::dim);
        g.setFont (font (11.0f, true));
        g.drawText (kit->packName.toUpperCase(), t.removeFromTop (t.getHeight() / 2).withTrimmedBottom (1), juce::Justification::bottomLeft, true);
        g.setColour (colours::text);
        g.setFont (font (17.0f, true));
        g.drawText (kit->name, t.withTrimmedTop (1), juce::Justification::topLeft, true);
    }

    // inspector panel
    g.setColour (colours::panel);
    g.fillRoundedRectangle (inspectorArea.toFloat(), 10.0f);

    auto* s = kit != nullptr ? kit->pads[(size_t) selectedPad].get() : nullptr;
    auto header = waveform.getBounds().withRight (chokeBox.getRight()).withY (inspectorArea.getY() + 12).withHeight (20);
    g.setFont (font (13.0f, true));
    g.setColour (s != nullptr ? familyColour (s->family) : colours::dim);
    const auto padLabel = "PAD " + juce::String (selectedPad + 1);
    g.drawText (padLabel, header, juce::Justification::centredLeft);
    if (s != nullptr)
    {
        auto rest = header.withTrimmedLeft (64);
        const double secs = s->audio.getNumSamples() / s->sampleRate;
        const auto info = juce::String (s->sampleRate / 1000.0, 1) + " kHz  " + juce::String (secs, 2) + " s  "
                        + (s->audio.getNumChannels() > 1 ? "stereo" : "mono");
        g.setFont (font (11.0f));
        g.setColour (colours::faint);
        const int infoW = 170;
        g.drawText (info, rest.removeFromRight (infoW), juce::Justification::centredRight);
        g.setFont (font (13.0f));
        g.setColour (colours::text);
        g.drawText (s->name, rest, juce::Justification::centredLeft, true);
    }

    // separators + choke caption
    g.setColour (colours::outline);
    const int sepX = velSens.getX() - 12;
    g.drawVerticalLine (sepX, (float) inspectorArea.getY() + 18, (float) inspectorArea.getBottom() - 18);
    g.setColour (colours::dim);
    g.setFont (font (10.5f, true));
    g.drawText ("CHOKE", chokeBox.getBounds().withY (level.getY()).withHeight (14), juce::Justification::centred);

    if (kit != nullptr && kit->numSkipped > 0)
    {
        g.setColour (colours::faint);
        g.setFont (font (11.0f));
        g.drawText (juce::String (kit->numSkipped) + " more samples in this kit don't fit on 16 pads",
                    padArea.withY (padArea.getBottom() - 2).withHeight (14), juce::Justification::centredRight);
    }
}

void SFMPlayerEditor::resized()
{
    auto r = getLocalBounds();
    topBar = r.removeFromTop (60);

    // top bar, right to left
    auto bar = topBar.reduced (16, 14);
    if (audioButton.isVisible())
    {
        audioButton.setBounds (bar.removeFromRight (96));
        bar.removeFromRight (10);
    }
    baseNoteBox.setBounds (bar.removeFromRight (170));
    bar.removeFromRight (8);
    channelBox.setBounds (bar.removeFromRight (82));
    bar.removeFromRight (8);
    midiLight.setBounds (bar.removeFromRight (64));
    bar.removeFromRight (16);

    // left side of the bar: wordmark, library, kit nav, kit title
    bar.removeFromLeft (150);
    libraryButton.setBounds (bar.removeFromLeft (juce::jmin (180, 40 + libraryButton.getBestWidthForHeight (32))));
    bar.removeFromLeft (24);
    prevKit.setBounds (bar.removeFromLeft (32));
    bar.removeFromLeft (4);
    nextKit.setBounds (bar.removeFromLeft (32));
    bar.removeFromLeft (14);
    kitTitleArea = bar.withY (topBar.getY() + 8).withHeight (topBar.getHeight() - 16);

    r = r.reduced (16, 0).withTrimmedBottom (16);
    browser.setBounds (r.removeFromLeft (260));
    r.removeFromLeft (16);

    inspectorArea = r.removeFromBottom (176);
    r.removeFromBottom (16);
    padArea = r;

    // 4x4 grid, pad 1 bottom-left
    const int gap = 10;
    const int cell = juce::jmin ((padArea.getWidth() - 3 * gap) / 4, (padArea.getHeight() - 3 * gap - 12) / 4);
    const int padW = (padArea.getWidth() - 3 * gap) / 4;   // full width; height from the square cell
    for (int i = 0; i < sfm::numPads; ++i)
    {
        const int col = i % 4, row = 3 - i / 4;
        pads[(size_t) i]->setBounds (padArea.getX() + col * (padW + gap), padArea.getY() + row * (cell + gap), padW, cell);
    }

    // inspector
    auto ins = inspectorArea.reduced (16, 12);
    auto kitKnobs = ins.removeFromRight (2 * 70);
    velSens.setBounds (kitKnobs.removeFromLeft (70).withTrimmedTop (28));
    master.setBounds (kitKnobs.withTrimmedTop (28));
    ins.removeFromRight (24);

    auto padKnobs = ins.removeFromRight (4 * 70 + 92);
    for (auto* k : { &level, &pan, &tune, &decay })
        k->setBounds (padKnobs.removeFromLeft (70).withTrimmedTop (28));
    chokeBox.setBounds (padKnobs.withTrimmedTop (28 + 20).withHeight (28).reduced (8, 0));
    ins.removeFromRight (16);

    waveform.setBounds (ins.withTrimmedTop (28));
}
