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
    setAccent (accent);
}

void LookAndFeel::setAccent (juce::Colour c)
{
    setColour (accentColourId, c);
    setColour (juce::TextEditor::focusedOutlineColourId, c.withAlpha (0.7f));
    setColour (juce::TextEditor::highlightColourId, c.withAlpha (0.35f));
    setColour (juce::CaretComponent::caretColourId, c);
    setColour (juce::TextButton::buttonOnColourId, c);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, c);
    setColour (juce::Slider::rotarySliderFillColourId, c);
    setColour (juce::Slider::textBoxHighlightColourId, c.withAlpha (0.35f));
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
    auto c = b.getToggleState() ? findColour (accentColourId) : base;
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

void Pad::setSample (const sfm::PadSample* s, const juce::String& note, const juce::String& key, bool isModified)
{
    sample = s;
    noteName = note;
    keyHint = key;
    modified = isModified;
    setTooltip (s != nullptr ? s->file.getFileNameWithoutExtension() : juce::String ("Drop a sound here"));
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
        g.drawText (dropHover ? "drop here" : "empty", r, juce::Justification::centred);
        if (dropHover)
        {
            g.setColour (findColour (accentColourId));
            g.drawRoundedRectangle (r.reduced (1.0f), corner, 2.5f);
        }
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

    if (dropHover)
    {
        g.setColour (findColour (accentColourId).withAlpha (0.18f));
        g.fillRoundedRectangle (r, corner);
        g.setColour (findColour (accentColourId));
        g.drawRoundedRectangle (r.reduced (1.0f), corner, 2.5f);
    }
    else
    {
        g.setColour (selected ? colours::text.withAlpha (0.85f) : colours::outline);
        g.drawRoundedRectangle (r, corner, selected ? 2.0f : 1.0f);
    }

    const bool lit = flash > 0.4f;
    auto content = r.reduced (12.0f, 10.0f);
    auto top = content.removeFromTop (24.0f);

    g.setColour (lit ? juce::Colours::black.withAlpha (0.85f) : fc);
    g.setFont (font (20.0f, true));
    g.drawText (sample->code, top, juce::Justification::centredLeft, false);

    if (modified)
    {
        // edited pad: a small dot after the instrument code
        const float x = top.getX() + juce::GlyphArrangement::getStringWidth (font (20.0f, true), sample->code) + 7.0f;
        g.setColour (lit ? juce::Colours::black.withAlpha (0.6f) : colours::text.withAlpha (0.75f));
        g.fillEllipse (x, top.getCentreY() - 3.0f, 6.0f, 6.0f);
    }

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
    if (e.mods.isPopupMenu())
    {
        if (onMenu != nullptr)
            onMenu (index);
        return;
    }
    if (onPress != nullptr)
        onPress (index, 0.85f);
}

void Pad::mouseDrag (const juce::MouseEvent& e)
{
    if (! dragged && sample != nullptr && ! e.mods.isPopupMenu() && e.getDistanceFromDragStart() > 6)
    {
        dragged = true;
        // inside the window: drop on another pad; outside: the editor turns it into a file drag
        if (auto* container = juce::DragAndDropContainer::findParentDragContainerFor (this))
            container->startDragging (drag::pad (index), this);
    }
}

bool Pad::isInterestedInDragSource (const SourceDetails& details)
{
    const auto d = details.description.toString();
    return d.startsWith ("sound:") || (d.startsWith ("pad:") && d.fromFirstOccurrenceOf (":", false, false).getIntValue() != index);
}

void Pad::itemDropped (const SourceDetails& details)
{
    setDropHover (false);
    const auto d = details.description.toString();
    if (d.startsWith ("sound:") && onDropFiles != nullptr)
        onDropFiles (index, { d.fromFirstOccurrenceOf (":", false, false) });
    else if (d.startsWith ("pad:") && onDropPad != nullptr)
        onDropPad (d.fromFirstOccurrenceOf (":", false, false).getIntValue(), index,
                   juce::ModifierKeys::currentModifiers.isAltDown());
}

bool Pad::isInterestedInFileDrag (const juce::StringArray& files)
{
    for (auto& f : files)
        if (juce::File (f).hasFileExtension ("wav;aif;aiff;flac;mp3;ogg"))
            return true;
    return false;
}

void Pad::filesDropped (const juce::StringArray& files, int, int)
{
    setDropHover (false);
    juce::StringArray audio;
    for (auto& f : files)
        if (juce::File (f).hasFileExtension ("wav;aif;aiff;flac;mp3;ogg"))
            audio.add (f);
    if (! audio.isEmpty() && onDropFiles != nullptr)
        onDropFiles (index, audio);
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

    // Ghost of the untouched sample, then what actually plays (with the decay envelope) on top.
    // Peaks and envelope are both shown on a sqrt scale so quiet tails stay visible.
    const float barW = inner.getWidth() / (float) bins;
    for (int pass = 0; pass < 2; ++pass)
    {
        const bool processed = pass == 1;
        if (processed && stop >= 1.0f)
            g.setColour (fc);
        else
            g.setColour (processed ? fc : fc.withAlpha (stop < 1.0f ? 0.16f : 0.0f));

        if (! processed && stop >= 1.0f)
            continue;

        for (int i = 0; i < bins; ++i)
        {
            const float x = (float) i / (float) bins;
            float p = std::sqrt (sample->peaks[(size_t) i]);
            if (processed && stop < 1.0f)
            {
                if (x >= stop)
                    break;
                const float q = x / stop;   // same curve as the engine: 1 - (t/D)^4
                p *= std::sqrt (juce::jmax (0.0f, 1.0f - (q * q) * (q * q)));
            }
            const float hh = juce::jmax (0.5f, p * half);
            g.fillRect (inner.getX() + (float) i * barW, mid - hh, juce::jmax (1.0f, barW - 0.5f), hh * 2.0f);
        }
    }

    if (stop < 1.0f)
    {
        const float sx = inner.getX() + stop * inner.getWidth();
        g.setColour (colours::text.withAlpha (0.25f));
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
        g.setColour (findColour (accentColourId).withAlpha (level));
        g.fillEllipse (dot.expanded (1.0f));
    }
    g.setColour (colours::dim);
    g.setFont (font (11.0f, true));
    g.drawText ("MIDI", r.withTrimmedLeft (2.0f), juce::Justification::centredLeft);
}

//==============================================================================
void drawImageFill (juce::Graphics& g, const juce::Image& image, juce::Rectangle<float> area, float opacity)
{
    if (! image.isValid())
        return;
    const juce::Graphics::ScopedSaveState state (g);
    g.reduceClipRegion (area.toNearestInt());
    g.setOpacity (opacity);
    g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
    const float scale = juce::jmax (area.getWidth() / (float) image.getWidth(), area.getHeight() / (float) image.getHeight());
    const auto size = juce::Point<float> ((float) image.getWidth(), (float) image.getHeight()) * scale;
    g.drawImage (image, juce::Rectangle<float> (size.x, size.y).withCentre (area.getCentre()));
}

static void drawCover (juce::Graphics& g, const std::optional<PackArt>& cover, const juce::String& name,
                       juce::Rectangle<float> r, float corner)
{
    juce::Path clip;
    clip.addRoundedRectangle (r, corner);
    const juce::Graphics::ScopedSaveState state (g);
    g.reduceClipRegion (clip);

    if (cover && cover->thumb.isValid())
    {
        g.setOpacity (1.0f);   // images are drawn with the current colour's alpha
        g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
        g.drawImage (cover->thumb, r);
    }
    else
    {
        // no artwork (yet): a tile in a colour derived from the pack name
        const auto hue = (float) (juce::uint32) name.hashCode() / (float) 0xffffffffu;
        g.setColour (juce::Colour::fromHSV (hue, 0.35f, 0.32f, 1.0f));
        g.fillRect (r);
        g.setColour (colours::text.withAlpha (cover ? 0.9f : 0.4f));
        g.setFont (font (juce::jlimit (10.0f, 15.0f, r.getWidth() / 9.0f), true));
        g.drawFittedText (name, r.reduced (r.getWidth() * 0.08f).toNearestInt(), juce::Justification::bottomLeft, 4, 0.8f);
    }
}

//==============================================================================
Browser::Browser (SFMPlayerProcessor& p, ArtCache& a) : processor (p), art (a)
{
    kitList.setRowHeight (30);
    kitList.setColour (juce::ListBox::backgroundColourId, juce::Colours::transparentBlack);
    addAndMakeVisible (kitList);

    soundList.setRowHeight (36);
    soundList.setColour (juce::ListBox::backgroundColourId, juce::Colours::transparentBlack);
    addChildComponent (soundList);

    search.setTextToShowWhenEmpty ("Search sounds", colours::faint);
    search.setFont (font (13.0f));
    search.setIndents (8, 6);
    search.setColour (juce::TextEditor::backgroundColourId, colours::raised.withAlpha (0.85f));
    search.onTextChange = [this] { refilterSounds(); };
    search.onReturnKey = [this] { soundList.grabKeyboardFocus(); if (soundList.getSelectedRow() < 0) soundList.selectRow (0); };
    search.onEscapeKey = [this] { search.clear(); refilterSounds(); soundList.grabKeyboardFocus(); };
    addChildComponent (search);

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

    auto kit = processor.getKit();
    const auto [kp, kk] = kit != nullptr ? lib.find (kit->folder) : std::pair<int, int> { -1, -1 };
    shownPack = kp >= 0 ? kp : (lib.isEmpty() ? -1 : 0);

    kitList.updateContent();
    if (kp == shownPack && kk >= 0)
    {
        kitList.selectRow (kk, false, true);
        kitList.scrollToEnsureRowIsOnscreen (kk);
    }
    else
        kitList.deselectAllRows();

    chooseButton.setVisible (lib.isEmpty());
    kitList.repaint();
    if (mode == Mode::sounds)
        ensureSoundIndex();
    repaint();
}

//==============================================================================
void Browser::setMode (Mode m)
{
    mode = m;
    kitList.setVisible (mode == Mode::kits);
    soundList.setVisible (mode == Mode::sounds);
    search.setVisible (mode == Mode::sounds);
    if (mode == Mode::sounds)
        ensureSoundIndex();
    resized();
    repaint();
    focusKits();
}

void Browser::ensureSoundIndex()
{
    // My Kits mixes packs and has no hits of its own: keep showing the last pack's sounds
    if (processor.getLibrary().isUserPack (shownPack))
    {
        if (sounds == nullptr)
            refilterSounds();
        return;
    }

    auto* pack = shownPackPtr();
    const auto key = pack != nullptr ? pack->folder.getFullPathName() : juce::String();
    if (key == soundsPack && sounds != nullptr)
        return;

    soundsPack = key;
    sounds = nullptr;
    if (pack != nullptr)
    {
        auto it = soundIndexes.find (key);
        if (it == soundIndexes.end())
            it = soundIndexes.emplace (key, sfm::scanSounds (pack->folder)).first;
        sounds = &it->second;
    }
    if (sounds == nullptr || ! sounds->categories.contains (category))
        category = {};
    refilterSounds();
    resized();
}

void Browser::refilterSounds()
{
    visibleSounds.clear();
    if (sounds != nullptr)
    {
        auto tokens = juce::StringArray::fromTokens (search.getText().toLowerCase(), " ", "");
        tokens.removeEmptyStrings();
        for (int i = 0; i < (int) sounds->sounds.size(); ++i)
        {
            auto& s = sounds->sounds[(size_t) i];
            if (category.isNotEmpty() && s.category != category)
                continue;
            const auto haystack = (s.name + " " + s.path + " " + s.category).toLowerCase();
            bool all = true;
            for (auto& t : tokens)
                all = all && haystack.contains (t);
            if (all)
                visibleSounds.push_back (i);
        }
    }
    soundModel.lastRow = -1;
    soundList.deselectAllRows();
    soundList.updateContent();
    soundList.setVerticalPosition (0.0);
    soundList.repaint();
    repaint (tabsArea);
    repaint (hintArea);
}

const sfm::SoundRef* Browser::soundAt (int row) const
{
    return sounds != nullptr && row >= 0 && row < (int) visibleSounds.size() ? &sounds->sounds[(size_t) visibleSounds[(size_t) row]] : nullptr;
}

int Browser::layoutChips (juce::Rectangle<int> area)
{
    chips.clear();
    if (sounds == nullptr || sounds->categories.isEmpty())
        return 0;

    const int h = 20, gap = 4;
    int x = area.getX(), y = area.getY();
    auto add = [&] (const juce::String& cat, const juce::String& label)
    {
        const int w = (int) juce::GlyphArrangement::getStringWidth (font (11.0f, true), label) + 14;
        if (x + w > area.getRight() && x > area.getX())
        {
            x = area.getX();
            y += h + gap;
        }
        chips.push_back ({ { x, y, w, h }, cat });
        x += w + gap;
    };
    add ({}, "All");
    for (auto& c : sounds->categories)
        add (c, sfm::shortCategoryLabel (c));
    return y + h - area.getY();
}

void Browser::previewRow (int row)
{
    if (auto* s = soundAt (row); s != nullptr && onPreview)
    {
        onPreview (s->file);
        soundModel.lastRow = row;
        soundModel.lastTime = juce::Time::getMillisecondCounter();
    }
}

int Browser::SoundModel::getNumRows()   { return (int) owner.visibleSounds.size(); }

void Browser::SoundModel::paintListBoxItem (int row, juce::Graphics& g, int w, int h, bool selected)
{
    auto* s = owner.soundAt (row);
    if (s == nullptr)
        return;
    auto r = juce::Rectangle<int> (w, h).reduced (4, 1);
    const auto accent = owner.findColour (accentColourId);
    if (selected)
    {
        g.setColour (accent.withAlpha (0.18f));
        g.fillRoundedRectangle (r.toFloat(), 5.0f);
    }
    g.setColour (familyColour (sfm::familyForCategory (s->category)).withAlpha (selected ? 1.0f : 0.7f));
    g.fillRoundedRectangle (r.toFloat().removeFromLeft (3.0f).reduced (0.0f, 7.0f), 1.5f);

    auto t = r.reduced (10, 3);
    g.setColour (selected ? colours::text : colours::text.withAlpha (0.85f));
    g.setFont (font (12.5f, selected));
    g.drawText (s->name, t.removeFromTop (t.getHeight() / 2 + 1), juce::Justification::bottomLeft, true);
    g.setColour (colours::text.withAlpha (0.42f));
    g.setFont (font (10.5f));
    const auto where = owner.category.isEmpty() ? (s->path.isEmpty() ? s->category : s->category + " / " + s->path) : s->path;
    g.drawText (where, t, juce::Justification::topLeft, true);
}

void Browser::SoundModel::selectedRowsChanged (int row)
{
    if (! owner.syncing && row >= 0)
        owner.previewRow (row);
}

void Browser::SoundModel::listBoxItemClicked (int row, const juce::MouseEvent& e)
{
    // clicking the selected row again replays it (selection changes already played it)
    if (! e.mods.isPopupMenu() && (row != lastRow || juce::Time::getMillisecondCounter() - lastTime > 200))
        owner.previewRow (row);
}

void Browser::SoundModel::returnKeyPressed (int row)
{
    if (auto* s = owner.soundAt (row); s != nullptr && owner.onAssign)
        owner.onAssign (s->file);
}

juce::var Browser::SoundModel::getDragSourceDescription (const juce::SparseSet<int>& rows)
{
    auto* s = rows.isEmpty() ? nullptr : owner.soundAt (rows[0]);
    return s != nullptr ? juce::var (drag::sound (s->file)) : juce::var();
}

juce::String Browser::SoundModel::getTooltipForRow (int row)
{
    auto* s = owner.soundAt (row);
    return s != nullptr ? s->file.getFullPathName() : juce::String();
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
    const auto accent = owner.findColour (accentColourId);
    if (selected)
    {
        g.setColour (accent.withAlpha (0.18f));
        g.fillRoundedRectangle (r.toFloat(), 5.0f);
        g.setColour (accent);
        g.fillRoundedRectangle (r.toFloat().removeFromLeft (3.0f).reduced (0.0f, 6.0f), 1.5f);
    }
    auto t = r.reduced (10, 0);
    g.setColour (selected ? accent : colours::faint);
    g.setFont (font (11.0f));
    g.drawText (juce::String (kit.number > 0 ? kit.number : row + 1).paddedLeft ('0', 2), t.removeFromLeft (24), juce::Justification::centredLeft);
    if (kit.group.isNotEmpty())
    {
        // kits grouped in subfolders (e.g. "505", "Modified"): show the group on the right
        g.setColour (colours::text.withAlpha (0.38f));
        g.setFont (font (10.5f));
        const int gw = juce::jmin (t.getWidth() / 2, (int) juce::GlyphArrangement::getStringWidth (font (10.5f), kit.group) + 4);
        g.drawText (kit.group, t.removeFromRight (gw), juce::Justification::centredRight, true);
        t.removeFromRight (6);
    }
    g.setColour (selected ? colours::text : colours::text.withAlpha (0.82f));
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

void Browser::KitModel::listBoxItemClicked (int row, const juce::MouseEvent& e)
{
    auto* p = owner.shownPackPtr();
    if (e.mods.isPopupMenu())
    {
        if (p != nullptr && row >= 0 && row < (int) p->kits.size() && owner.onKitMenu)
            owner.onKitMenu (p->kits[(size_t) row]);
        return;
    }
    selectedRowsChanged (row);
}

void Browser::paint (juce::Graphics& g)
{
    const auto bounds = getLocalBounds().toFloat();
    juce::Path shape;
    shape.addRoundedRectangle (bounds, 10.0f);

    auto* pack = shownPackPtr();
    const auto cover = pack != nullptr ? art.get (pack->folder) : std::nullopt;

    {
        const juce::Graphics::ScopedSaveState state (g);
        g.reduceClipRegion (shape);
        g.setColour (colours::panel);
        g.fillRect (bounds);

        if (cover && cover->blurred.isValid())
        {
            // the cover as a soft backdrop, fading into the panel towards the bottom
            drawImageFill (g, cover->blurred, bounds.withHeight (bounds.getHeight() * 0.75f).expanded (40.0f), 0.85f);
            juce::ColourGradient fade (colours::panel.withAlpha (0.45f), 0.0f, 0.0f,
                                       colours::panel, 0.0f, bounds.getHeight() * 0.72f, false);
            fade.addColour (0.3, colours::panel.withAlpha (0.78f));
            g.setGradientFill (fade);
            g.fillRect (bounds);
        }
    }

    if (pack != nullptr)
    {
        if (bannerHover)
        {
            g.setColour (juce::Colours::white.withAlpha (0.06f));
            g.fillRoundedRectangle (banner.toFloat().expanded (4.0f), 8.0f);
        }

        auto b = banner;
        auto coverArea = b.removeFromLeft (b.getHeight()).toFloat();
        drawCover (g, cover, pack->name, coverArea, 6.0f);
        g.setColour (juce::Colours::white.withAlpha (0.1f));
        g.drawRoundedRectangle (coverArea, 6.0f, 1.0f);

        b.removeFromLeft (14);
        auto text = b.reduced (0, 2);
        g.setColour (colours::text);
        g.setFont (font (15.0f, true));
        g.drawFittedText (pack->name, text.removeFromTop (40), juce::Justification::topLeft, 2, 0.9f);
        g.setColour (colours::text.withAlpha (0.6f));
        g.setFont (font (12.0f));
        g.drawText (juce::String ((int) pack->kits.size()) + (pack->kits.size() == 1 ? " kit" : " kits"), text.removeFromTop (18), juce::Justification::topLeft);
        g.setColour (bannerHover ? findColour (accentColourId) : colours::text.withAlpha (0.45f));
        g.setFont (font (11.5f, true));
        const int numPacks = (int) processor.getLibrary().getPacks().size();
        g.drawText (juce::String (numPacks) + (numPacks == 1 ? " pack  >" : " packs  >"), text, juce::Justification::bottomLeft);
    }

    // tabs
    {
        const auto accent = findColour (accentColourId);
        auto drawTab = [&] (juce::Rectangle<int> r, const juce::String& label, const juce::String& count, bool active)
        {
            g.setFont (font (11.0f, true));
            g.setColour (active ? colours::text : colours::dim);
            const int labelW = (int) juce::GlyphArrangement::getStringWidth (font (11.0f, true), label);
            g.drawText (label, r, juce::Justification::centredLeft);
            if (count.isNotEmpty())
            {
                g.setFont (font (10.5f));
                g.setColour (colours::faint);
                g.drawText (count, r.withTrimmedLeft (labelW + 6), juce::Justification::centredLeft);
            }
            if (active)
            {
                g.setColour (accent);
                g.fillRoundedRectangle ((float) r.getX(), (float) r.getBottom() - 2.0f, (float) labelW, 2.0f, 1.0f);
            }
        };
        auto* pack = shownPackPtr();
        drawTab (kitsTab, "KITS", pack != nullptr ? juce::String ((int) pack->kits.size()) : juce::String(), mode == Mode::kits);
        const auto soundCount = mode == Mode::sounds && sounds != nullptr
                                    ? (visibleSounds.size() == sounds->sounds.size() ? juce::String ((int) sounds->sounds.size())
                                                                                     : juce::String ((int) visibleSounds.size()) + "/" + juce::String ((int) sounds->sounds.size()))
                                    : juce::String();
        drawTab (soundsTab, "SOUNDS", soundCount, mode == Mode::sounds);
    }

    if (mode == Mode::sounds)
    {
        for (auto& [r, cat] : chips)
        {
            const bool on = cat == category;
            const auto c = cat.isEmpty() ? findColour (accentColourId) : familyColour (sfm::familyForCategory (cat));
            const auto rf = r.toFloat();
            if (on)
            {
                g.setColour (c);
                g.fillRoundedRectangle (rf, rf.getHeight() * 0.5f);
            }
            else
            {
                g.setColour (colours::raised.withAlpha (0.8f));
                g.fillRoundedRectangle (rf, rf.getHeight() * 0.5f);
                g.setColour (c.withAlpha (0.35f));
                g.drawRoundedRectangle (rf.reduced (0.5f), rf.getHeight() * 0.5f, 1.0f);
            }
            g.setColour (on ? juce::Colours::black.withAlpha (0.85f) : c.interpolatedWith (colours::text, 0.35f));
            g.setFont (font (11.0f, true));
            g.drawText (cat.isEmpty() ? juce::String ("All") : sfm::shortCategoryLabel (cat), r, juce::Justification::centred);
        }

        g.setColour (colours::faint);
        g.setFont (font (11.0f));
        if (sounds == nullptr && processor.getLibrary().isUserPack (shownPack))
            g.drawFittedText ("Open a pack to browse its sounds; they stay here while you edit your kits.",
                              soundList.getBounds().reduced (16, 0).withHeight (50), juce::Justification::centred, 3);
        else if (sounds != nullptr && sounds->sounds.empty())
            g.drawFittedText ("This pack has no Individual Hits folder.", soundList.getBounds().reduced (16, 0).withHeight (40),
                              juce::Justification::centred, 2);
        else
            g.drawText ("Drag onto a pad, or press Return for pad " + juce::String (getTargetPad ? getTargetPad() + 1 : 1),
                        hintArea, juce::Justification::centred);
    }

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

void Browser::mouseDown (const juce::MouseEvent& e)
{
    const auto pos = e.getPosition();
    if (kitsTab.contains (pos))  { setMode (Mode::kits); return; }
    if (soundsTab.contains (pos)) { setMode (Mode::sounds); return; }
    if (mode == Mode::sounds)
        for (auto& [r, cat] : chips)
            if (r.contains (pos))
            {
                category = (category == cat ? juce::String() : cat);
                refilterSounds();
                repaint();
                return;
            }

    if (banner.expanded (4).contains (e.getPosition()) && shownPackPtr() != nullptr && onBrowsePacks)
        onBrowsePacks();
}

void Browser::mouseMove (const juce::MouseEvent& e)
{
    const bool over = banner.expanded (4).contains (e.getPosition()) && shownPackPtr() != nullptr;
    if (over != bannerHover)
    {
        bannerHover = over;
        setMouseCursor (over ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor);
        repaint (banner.expanded (6));
    }
}

void Browser::mouseExit (const juce::MouseEvent& e)
{
    mouseMove (e.withNewPosition (juce::Point<int> (-100, -100)));
}

void Browser::resized()
{
    auto r = getLocalBounds().reduced (14, 14);
    banner = r.removeFromTop (96);
    r.removeFromTop (18);
    tabsArea = r.removeFromTop (20).withTrimmedLeft (6);
    kitsTab = tabsArea.withWidth (70);
    soundsTab = tabsArea.withTrimmedLeft (84).withWidth (110);
    r.removeFromTop (8);

    kitList.setBounds (r.withTrimmedLeft (-4).withTrimmedRight (-4));

    auto s = r;
    search.setBounds (s.removeFromTop (28));
    s.removeFromTop (10);
    const int chipsH = layoutChips (s);
    s.removeFromTop (chipsH + (chipsH > 0 ? 10 : 0));
    hintArea = s.removeFromBottom (20);
    s.removeFromBottom (4);
    soundList.setBounds (s.withTrimmedLeft (-4).withTrimmedRight (-4));

    chooseButton.setBounds (kitList.getBounds().withSizeKeepingCentre (200, 32).translated (0, 24));
}

//==============================================================================
PackBrowser::PackBrowser (SFMPlayerProcessor& p, ArtCache& a) : processor (p), art (a)
{
    filter.setTextToShowWhenEmpty ("Type to filter packs", colours::faint);
    filter.setFont (font (14.0f));
    filter.setIndents (10, 7);
    filter.onTextChange = [this] { refilter(); };
    filter.addKeyListener (this);
    addAndMakeVisible (filter);

    view.setViewedComponent (&wall, false);
    view.setScrollBarsShown (true, false);
    view.setScrollBarThickness (8);
    addAndMakeVisible (view);

    done.onClick = [this] { close(); };
    addAndMakeVisible (done);

    setWantsKeyboardFocus (false);
    setAlwaysOnTop (false);
}

int PackBrowser::focusPack() const
{
    const int i = hover >= 0 ? hover : highlight;
    return i >= 0 && i < (int) visible.size() ? visible[(size_t) i] : -1;
}

void PackBrowser::open()
{
    filter.clear();
    refilter();

    if (auto kit = processor.getKit())
    {
        const auto p = processor.getLibrary().find (kit->folder).first;
        if (auto it = std::find (visible.begin(), visible.end(), p); it != visible.end())
            highlight = (int) (it - visible.begin());
    }

    toFront (false);
    setVisible (true);
    resized();
    ensureVisible (highlight);
    filter.grabKeyboardFocus();
}

void PackBrowser::close()
{
    hover = -1;
    setVisible (false);
    if (onClose)
        onClose();
}

void PackBrowser::refilter()
{
    auto& packs = processor.getLibrary().getPacks();
    const int previous = highlight >= 0 && highlight < (int) visible.size() ? visible[(size_t) highlight] : -1;
    const auto f = filter.getText().trim();

    visible.clear();
    for (int i = 0; i < (int) packs.size(); ++i)
        if (f.isEmpty() || packs[(size_t) i].name.containsIgnoreCase (f))
            visible.push_back (i);

    auto it = std::find (visible.begin(), visible.end(), previous);
    highlight = visible.empty() ? -1 : (it != visible.end() && f.isEmpty() ? (int) (it - visible.begin()) : 0);
    hover = -1;
    resized();
    repaint();
}

void PackBrowser::moveHighlight (int delta)
{
    if (visible.empty())
        return;
    highlight = juce::jlimit (0, (int) visible.size() - 1, (highlight < 0 ? 0 : highlight) + delta);
    hover = -1;
    ensureVisible (highlight);
    repaint();
}

void PackBrowser::ensureVisible (int i)
{
    if (i < 0)
        return;
    auto t = wall.tileBounds (i).expanded (0, Wall::gap);
    const int y = view.getViewPositionY();
    if (t.getY() < y)
        view.setViewPosition (0, juce::jmax (0, t.getY()));
    else if (t.getBottom() > y + view.getHeight())
        view.setViewPosition (0, t.getBottom() - view.getHeight());
}

void PackBrowser::pick (int i)
{
    if (i < 0 || i >= (int) visible.size())
        return;
    const int pack = visible[(size_t) i];
    close();
    if (onPick)
        onPick (pack);
}

void PackBrowser::setHover (int i)
{
    if (i != hover)
    {
        hover = i;
        repaint();
    }
}

bool PackBrowser::keyPressed (const juce::KeyPress& key, juce::Component*)
{
    if (key == juce::KeyPress::escapeKey)
    {
        if (filter.getText().isNotEmpty()) filter.clear(), refilter();
        else                               close();
        return true;
    }
    if (key == juce::KeyPress::returnKey)          { pick (highlight); return true; }
    if (key == juce::KeyPress::leftKey)            { moveHighlight (-1); return true; }
    if (key == juce::KeyPress::rightKey)           { moveHighlight (1); return true; }
    if (key == juce::KeyPress::upKey)              { moveHighlight (-wall.columns); return true; }
    if (key == juce::KeyPress::downKey)            { moveHighlight (wall.columns); return true; }
    return false;
}

void PackBrowser::paint (juce::Graphics& g)
{
    const auto bounds = getLocalBounds().toFloat();
    g.fillAll (colours::background);

    // backdrop: the focused pack's cover, blurred and dimmed
    if (const int p = focusPack(); p >= 0)
        if (auto cover = art.get (processor.getLibrary().getPacks()[(size_t) p].folder); cover && cover->blurred.isValid())
        {
            drawImageFill (g, cover->blurred, bounds.expanded (60.0f), 0.55f);
            g.setColour (colours::background.withAlpha (0.62f));
            g.fillRect (bounds);
        }

    juce::ColourGradient vignette (juce::Colours::transparentBlack, bounds.getCentreX(), bounds.getCentreY(),
                                   juce::Colours::black.withAlpha (0.45f), 0.0f, 0.0f, true);
    g.setGradientFill (vignette);
    g.fillRect (bounds);

    auto t = titleArea;
    g.setColour (colours::text);
    g.setFont (font (22.0f, true));
    g.drawText ("Packs", t.removeFromLeft (90), juce::Justification::centredLeft);
    g.setColour (colours::text.withAlpha (0.5f));
    g.setFont (font (13.0f));
    const auto total = processor.getLibrary().getPacks().size();
    g.drawText (visible.size() == total ? juce::String ((int) total)
                                        : juce::String ((int) visible.size()) + " of " + juce::String ((int) total),
                t, juce::Justification::centredLeft);

    if (visible.empty())
    {
        g.setColour (colours::dim);
        g.setFont (font (14.0f));
        g.drawText ("No packs match \"" + filter.getText() + "\"", view.getBounds(), juce::Justification::centred);
    }
}

void PackBrowser::resized()
{
    auto r = getLocalBounds().reduced (28, 20);
    auto header = r.removeFromTop (36);
    done.setBounds (header.removeFromRight (80));
    header.removeFromRight (12);
    filter.setBounds (header.removeFromRight (juce::jmin (320, header.getWidth() / 2)));
    titleArea = header;
    r.removeFromTop (20);
    view.setBounds (r);
    wall.layout (r.getWidth() - view.getScrollBarThickness() - 4);
}

void PackBrowser::Wall::layout (int width)
{
    columns = juce::jmax (1, (width + gap) / (targetTile + gap));
    tile = (width - (columns - 1) * gap) / columns;
    const int n = (int) owner.visible.size();
    const int rows = (n + columns - 1) / columns;
    setSize (width, juce::jmax (1, rows * (tile + caption + gap)));
}

juce::Rectangle<int> PackBrowser::Wall::tileBounds (int i) const
{
    return { (i % columns) * (tile + gap), (i / columns) * (tile + caption + gap) + 4, tile, tile };
}

int PackBrowser::Wall::indexAt (juce::Point<int> p) const
{
    for (int i = 0; i < (int) owner.visible.size(); ++i)
        if (tileBounds (i).withHeight (tile + caption).contains (p))
            return i;
    return -1;
}

void PackBrowser::Wall::paint (juce::Graphics& g)
{
    auto& packs = owner.processor.getLibrary().getPacks();
    const auto accent = findColour (accentColourId);
    const auto clip = g.getClipBounds();

    for (int i = 0; i < (int) owner.visible.size(); ++i)
    {
        const auto tileArea = tileBounds (i);
        if (! clip.intersects (tileArea.withHeight (tile + caption).expanded (6)))
            continue;   // only touch (and load) covers that are on screen

        auto& pack = packs[(size_t) owner.visible[(size_t) i]];
        const bool lit = i == owner.highlight, hovered = i == owner.hover;
        auto r = tileArea.toFloat();
        if (hovered)
            r = r.expanded (3.0f);

        // drop shadow
        g.setColour (juce::Colours::black.withAlpha (hovered ? 0.5f : 0.3f));
        g.fillRoundedRectangle (r.translated (0.0f, hovered ? 6.0f : 3.0f), 8.0f);

        drawCover (g, owner.art.get (pack.folder), pack.name, r, 8.0f);

        if (lit)
        {
            g.setColour (accent);
            g.drawRoundedRectangle (r.expanded (3.0f), 10.0f, 2.5f);
        }
        else
        {
            g.setColour (juce::Colours::white.withAlpha (0.08f));
            g.drawRoundedRectangle (r, 8.0f, 1.0f);
        }

        auto text = tileArea.withY (tileArea.getBottom() + 8).withHeight (caption - 8);
        g.setColour (lit || hovered ? colours::text : colours::text.withAlpha (0.8f));
        g.setFont (font (12.5f, lit));
        g.drawText (pack.name, text.removeFromTop (16), juce::Justification::centredLeft, true);
        g.setColour (colours::text.withAlpha (0.45f));
        g.setFont (font (11.0f));
        g.drawText (juce::String ((int) pack.kits.size()) + (pack.kits.size() == 1 ? " kit" : " kits"), text.removeFromTop (16), juce::Justification::centredLeft);
    }
}

void PackBrowser::Wall::mouseDown (const juce::MouseEvent& e)
{
    owner.pick (indexAt (e.getPosition()));
}

void PackBrowser::Wall::mouseMove (const juce::MouseEvent& e)
{
    const int i = indexAt (e.getPosition());
    setMouseCursor (i >= 0 ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor);
    owner.setHover (i);
}

void PackBrowser::Wall::mouseExit (const juce::MouseEvent&)
{
    owner.setHover (-1);
}
} // namespace ui

//==============================================================================
SFMPlayerEditor::SFMPlayerEditor (SFMPlayerProcessor& p)
    : AudioProcessorEditor (p), processor (p), browser (p, artCache), packBrowser (p, artCache)
{
    setLookAndFeel (&lookAndFeel);
    artCache.userKitsFolder = sfm::Library::userKitsFolder();

    addAndMakeVisible (browser);
    browser.onChooseFolder = [this] { chooseLibraryFolder(); };
    browser.onBrowsePacks = [this] { packBrowser.open(); };

    addChildComponent (packBrowser);
    packBrowser.onPick = [this] (int packIndex)
    {
        auto& packs = processor.getLibrary().getPacks();
        if (packIndex < 0 || packIndex >= (int) packs.size())
            return;
        auto current = processor.getKit();
        const bool alreadyThere = current != nullptr && processor.getLibrary().find (current->folder).first == packIndex;
        if (! alreadyThere && ! packs[(size_t) packIndex].kits.empty())
            processor.loadKit (packs[(size_t) packIndex].kits.front());
    };
    packBrowser.onClose = [this] { browser.focusKits(); };

    for (int i = 0; i < sfm::numPads; ++i)
    {
        pads[(size_t) i] = std::make_unique<ui::Pad> (i);
        pads[(size_t) i]->onPress = [this] (int pad, float vel)
        {
            processor.triggerPad (pad, vel);
            selectPad (pad);
        };
        pads[(size_t) i]->onDropFiles = [this] (int pad, const juce::StringArray& files) { dropFilesOnPads (pad, files); };
        pads[(size_t) i]->onDropPad = [this] (int from, int to, bool copy)
        {
            processor.movePad (from, to, copy);
            selectPad (to);
            processor.triggerPad (to, 0.85f);
        };
        pads[(size_t) i]->onMenu = [this] (int pad) { showPadMenu (pad); };
        addAndMakeVisible (*pads[(size_t) i]);
    }

    browser.onPreview = [this] (const juce::File& f) { processor.previewFile (f); };
    browser.onAssign = [this] (const juce::File& f) { dropFilesOnPads (selectedPad, { f.getFullPathName() }); };
    browser.getTargetPad = [this] { return selectedPad; };

    revertButton.setTooltip ("Undo all pad edits in this kit");
    revertButton.onClick = [this] { processor.revertKit(); };
    addChildComponent (revertButton);

    saveButton.setTooltip ("Save this kit to My Kits (Cmd+S)");
    saveButton.onClick = [this] { saveKit (false); };
    addChildComponent (saveButton);

    browser.onKitMenu = [this] (const sfm::KitRef& ref) { showUserKitMenu (ref); };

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

    updateButton.onClick = [this] { showUpdateDialog(); };
    addChildComponent (updateButton);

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
    artCache.addChangeListener (this);
    updater->addChangeListener (this);
    updater->checkAutomatically();
    updateUpdateButton();
    refreshKit();
    selectPad (0);
    startTimerHz (30);

    // Dev aid: SFM_SNAPSHOT=/path/file.png renders the UI to a PNG shortly after opening.
    if (auto snap = juce::SystemStats::getEnvironmentVariable ("SFM_SNAPSHOT", {}); snap.isNotEmpty())
        juce::Timer::callAfterDelay (1500, [safe = juce::Component::SafePointer<SFMPlayerEditor> (this), snap]
        {
            if (safe == nullptr) return;
            const auto mode = juce::SystemStats::getEnvironmentVariable ("SFM_SNAPSHOT_MODE", {});
            if (mode == "packs")
                safe->packBrowser.open();
            if (auto d = juce::SystemStats::getEnvironmentVariable ("SFM_SNAPSHOT_DECAY", {}); d.isNotEmpty())
                safe->decay.slider.setValue (d.getDoubleValue());
            if (mode == "sounds")
            {
                safe->browser.showSounds();
                const auto file = juce::SystemStats::getEnvironmentVariable ("SFM_SNAPSHOT_PAD_FILE", {});
                if (file.isNotEmpty())
                    safe->dropFilesOnPads (2, { file });
                safe->processor.movePad (0, 5, false);
            }
            if (auto name = juce::SystemStats::getEnvironmentVariable ("SFM_SNAPSHOT_SAVE", {}); name.isNotEmpty())
                safe->processor.saveAsUserKit (name);
            safe->processor.triggerPad (0, 1.0f);
            safe->processor.triggerPad (6, 0.6f);
            juce::Timer::callAfterDelay (400, [safe, snap]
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
    artCache.removeChangeListener (this);
    updater->removeChangeListener (this);
    setLookAndFeel (nullptr);
}

void SFMPlayerEditor::changeListenerCallback (juce::ChangeBroadcaster* source)
{
    if (source == &artCache)
    {
        updatePackArt();
        browser.repaint();
        if (packBrowser.isVisible())
            packBrowser.repaint();
        repaint();
        return;
    }
    if (source == &updater.get())
    {
        updateUpdateButton();
        handleUpdateResult();
        return;
    }
    refreshKit();
}

void SFMPlayerEditor::updatePackArt()
{
    headerArt.reset();
    if (kit != nullptr)
    {
        const auto [p, k] = processor.getLibrary().find (kit->folder);
        juce::ignoreUnused (k);
        if (p >= 0)
            headerArt = artCache.get (processor.getLibrary().getPacks()[(size_t) p].folder);
    }
    if (headerArt)
        accentTarget = headerArt->accent;
    else if (kit == nullptr)
        accentTarget = ui::colours::accent;
}

void SFMPlayerEditor::applyAccent (juce::Colour c)
{
    accentNow = c;
    lookAndFeel.setAccent (c);
    repaint();
}

void SFMPlayerEditor::refreshKit()
{
    kit = processor.getKit();
    const int base = processor.getBaseNote();

    for (int i = 0; i < sfm::numPads; ++i)
        pads[(size_t) i]->setSample (kit != nullptr ? kit->pads[(size_t) i].get() : nullptr,
                                     noteName (base + i), juce::String::charToString ((juce::juce_wchar) padKeys[i]),
                                     kit != nullptr && kit->isPadModified (i));
    revertButton.setVisible (kit != nullptr && kit->isModified());
    saveButton.setVisible (kit != nullptr && kit->isModified());

    auto root = processor.getLibrary().getRoot();
    libraryButton.setButtonText (root == juce::File() ? "Choose library..." : root.getFileName());
    baseNoteBox.setSelectedId (base + 1, juce::dontSendNotification);
    channelBox.setSelectedId (processor.getMidiChannel() + 1, juce::dontSendNotification);

    browser.refresh();
    updatePackArt();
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
    const auto colour = s != nullptr ? ui::familyColour (s->family) : findColour (ui::accentColourId);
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

    // fade the accent towards the selected pack's colour
    if (accentNow != accentTarget)
    {
        auto next = accentNow.interpolatedWith (accentTarget, 0.22f);
        const auto close = std::abs (next.getFloatRed() - accentTarget.getFloatRed())
                         + std::abs (next.getFloatGreen() - accentTarget.getFloatGreen())
                         + std::abs (next.getFloatBlue() - accentTarget.getFloatBlue()) < 0.02f;
        applyAccent (close ? accentTarget : next);
    }

    // standalone: keep every MIDI input open, including devices plugged in later
    if (--midiPollCountdown <= 0)
    {
        midiPollCountdown = 60;
        if (standalone::isStandalone())
        {
            if (juce::SystemStats::getEnvironmentVariable ("SFM_SNAPSHOT", {}).isEmpty())   // test runs must not overwrite the user's state
                standalone::saveState();   // so edits survive a crash or force-quit, not just a normal quit
            auto names = standalone::enableAllMidiInputs();
            midiLight.setTooltip (names.isEmpty() ? "No MIDI inputs enabled" : "Listening to: " + names.joinIntoString (", "));
        }
        else
        {
            midiLight.setTooltip ("MIDI from the host");
        }
    }
}

//==============================================================================
void SFMPlayerEditor::updateUpdateButton()
{
    using S = Updater::State;
    const auto state = updater->getState();
    const auto version = updater->getRelease().version;
    juce::String text, tip;
    switch (state)
    {
        case S::available:   text = "Update available: " + version;  tip = "SFM Player " + version + " is available (you have " + Updater::currentVersion() + ")"; break;
        case S::downloading: text = "Downloading " + juce::String (juce::roundToInt (updater->getProgress() * 100.0f)) + "%"; tip = "Downloading SFM Player " + version; break;
        case S::ready:       text = "Install update " + version;     tip = "The update is downloaded and verified: click to open the installer"; break;
        case S::checking:    text = awaitingUpdateResult ? "Checking..." : juce::String(); break;
        case S::idle: case S::upToDate: case S::failed: break;
    }

    const bool show = text.isNotEmpty();
    updateButton.setButtonText (text);
    updateButton.setTooltip (tip);
    updateButton.setColour (juce::TextButton::buttonColourId,
                            state == S::available || state == S::ready ? findColour (ui::accentColourId).withAlpha (0.35f)
                                                                       : ui::colours::raised);
    if (show != updateButton.isVisible())
    {
        updateButton.setVisible (show);
        resized();
    }
}

void SFMPlayerEditor::handleUpdateResult()
{
    using S = Updater::State;
    const auto state = updater->getState();

    if (state == S::ready && awaitingUpdateResult)
    {
        awaitingUpdateResult = false;
        showUpdateDialog();   // straight on to installing
        return;
    }
    if (! awaitingUpdateResult || (state != S::upToDate && state != S::failed && state != S::available))
        return;

    awaitingUpdateResult = false;
    if (state == S::available)
    {
        showUpdateDialog();
        return;
    }
    const auto err = updater->getError();
    updater->reset();
    if (state == S::upToDate)
        juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::InfoIcon, "You're up to date",
                                                "SFM Player " + Updater::currentVersion() + " is the latest version.", {}, this);
    else
        juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, "Update failed", err, {}, this);
}

void SFMPlayerEditor::showUpdateDialog()
{
    using S = Updater::State;
    const auto state = updater->getState();
    const auto r = updater->getRelease();
    if (dialog != nullptr || (state != S::available && state != S::ready))
        return;

    const bool standaloneApp = standalone::isStandalone();
    const auto message = state == S::ready
        ? juce::String ("The installer for SFM Player ") + r.version + " is downloaded and verified. It updates both the app and the Audio Unit.\n\n"
              + (standaloneApp ? "SFM Player quits when the installer opens; your kit and settings are kept."
                               : "Restart your DAW (or rescan plugins) after installing to load the new version.")
        : "SFM Player " + r.version + " is available. You have " + Updater::currentVersion() + ".\n\n"
              "The installer is downloaded from GitHub and its checksum verified before it opens.";

    dialog = std::make_unique<juce::AlertWindow> (state == S::ready ? "Install update" : "Update available",
                                                  message, juce::MessageBoxIconType::NoIcon, this);
    dialog->setLookAndFeel (&lookAndFeel);
    dialog->addButton (state == S::ready ? "Install" : "Download and install", 1, juce::KeyPress (juce::KeyPress::returnKey));
    dialog->addButton ("What's new", 2);
    if (state == S::available)
        dialog->addButton ("Skip this version", 3);
    dialog->addButton ("Later", 0, juce::KeyPress (juce::KeyPress::escapeKey));

    dialog->enterModalState (true, juce::ModalCallbackFunction::create ([this, state, r, standaloneApp] (int result)
    {
        juce::MessageManager::callAsync ([safe = juce::Component::SafePointer<SFMPlayerEditor> (this)]
        {
            if (safe != nullptr)
                safe->dialog.reset();
        });

        if (result == 2)
        {
            juce::URL (r.pageUrl).launchInDefaultBrowser();
        }
        else if (result == 3)
        {
            updater->skipVersion();
        }
        else if (result == 1 && state == S::available)
        {
            awaitingUpdateResult = true;
            updater->download();
        }
        else if (result == 1 && state == S::ready)
        {
            if (! updater->openInstaller())
            {
                juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, "Update failed",
                                                        "Could not open the installer.", {}, this);
            }
            else if (standaloneApp)
            {
                // quit so the installer can replace the app; the standalone wrapper saves state on quit
                juce::Timer::callAfterDelay (500, [] { juce::JUCEApplicationBase::quit(); });
            }
        }
    }), false);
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
    menu.addSeparator();
    if (processor.isUserKit())
        menu.addItem ("Save kit", [this] { saveKit (false); });
    menu.addItem ("Save kit as...", processor.getKit() != nullptr, false, [this] { saveKit (true); });
    menu.addItem ("Show My Kits folder", [] {
        auto dir = sfm::Library::userKitsFolder();
        dir.createDirectory();
        dir.revealToUser();
    });
    menu.addSeparator();
    menu.addItem ("Check for updates...", updater->getState() != Updater::State::downloading, false, [this]
    {
        awaitingUpdateResult = true;
        updater->checkNow();
    });
    menu.addItem ("Check for updates automatically", true, updater->isAutomatic(),
                  [this] { updater->setAutomatic (! updater->isAutomatic()); });
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (libraryButton));
}

//==============================================================================
void SFMPlayerEditor::askForName (const juce::String& title, const juce::String& message, const juce::String& initial,
                                  const juce::String& okText, std::function<void (const juce::String&)> onOk)
{
    dialog = std::make_unique<juce::AlertWindow> (title, message, juce::MessageBoxIconType::NoIcon, this);
    dialog->setLookAndFeel (&lookAndFeel);
    dialog->addTextEditor ("name", initial);
    dialog->addButton (okText, 1, juce::KeyPress (juce::KeyPress::returnKey));
    dialog->addButton ("Cancel", 0, juce::KeyPress (juce::KeyPress::escapeKey));
    if (auto* editor = dialog->getTextEditor ("name"))
    {
        editor->setSelectAllWhenFocused (true);
        editor->setFont (ui::font (14.0f));
    }

    dialog->enterModalState (true, juce::ModalCallbackFunction::create ([this, onOk] (int result)
    {
        const auto name = dialog != nullptr ? dialog->getTextEditorContents ("name").trim() : juce::String();
        juce::MessageManager::callAsync ([safe = juce::Component::SafePointer<SFMPlayerEditor> (this)]
        {
            if (safe != nullptr)
                safe->dialog.reset();
        });
        if (result == 1 && name.isNotEmpty())
            onOk (name);
    }), false);
}

void SFMPlayerEditor::saveKit (bool askName)
{
    if (kit == nullptr)
        return;

    if (! askName && processor.isUserKit())
    {
        if (! processor.saveUserKit())
            juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, "Couldn't save the kit",
                                                    "Writing " + kit->folder.getFullPathName() + " failed.");
        return;
    }

    const auto suggestion = processor.isUserKit() ? kit->name + " copy"
                                                  : kit->name + (kit->packName.isNotEmpty() ? " (" + kit->packName.upToLastOccurrenceOf (" From Mars", false, true) + ")" : juce::String());
    askForName ("Save kit", "Saves the samples on all 16 pads and their level, pan, tune, decay and choke settings to My Kits.",
                suggestion, "Save", [this] (const juce::String& name)
    {
        if (processor.saveAsUserKit (name) == juce::File())
            juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, "Couldn't save the kit",
                                                    "Writing to " + sfm::Library::userKitsFolder().getFullPathName() + " failed.");
    });
}

void SFMPlayerEditor::showUserKitMenu (const sfm::KitRef& ref)
{
    if (! sfm::isUserKitFile (ref.folder))
        return;

    juce::PopupMenu menu;
    menu.addSectionHeader (ref.name);
    menu.addItem ("Rename...", [this, ref]
    {
        askForName ("Rename kit", {}, ref.name, "Rename", [this, ref] (const juce::String& name)
        {
            if (name != ref.name && ! processor.renameUserKit (ref.folder, name))
                juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, "Couldn't rename the kit",
                                                        "A kit called \"" + name + "\" may already exist.");
        });
    });
    menu.addItem ("Show in Finder", [f = ref.folder] { f.revealToUser(); });
    menu.addSeparator();
    menu.addItem ("Move to Trash", [this, ref]
    {
        juce::AlertWindow::showOkCancelBox (juce::MessageBoxIconType::QuestionIcon, "Move \"" + ref.name + "\" to the Trash?",
                                            "Only the kit file is removed; the samples stay where they are.",
                                            "Move to Trash", "Cancel", this,
                                            juce::ModalCallbackFunction::create ([this, ref] (int result)
                                            {
                                                if (result == 1)
                                                    processor.deleteUserKit (ref.folder);
                                            }));
    });
    menu.showMenuAsync (juce::PopupMenu::Options().withMousePosition());
}

//==============================================================================
void SFMPlayerEditor::dropFilesOnPads (int pad, const juce::StringArray& files)
{
    // several files fill consecutive pads
    int target = pad;
    for (auto& f : files)
    {
        if (target >= sfm::numPads)
            break;
        if (processor.replacePad (target, juce::File (f)))
            ++target;
    }
    if (target > pad)
    {
        selectPad (pad);
        processor.triggerPad (pad, 0.85f);
    }
}

void SFMPlayerEditor::showPadMenu (int pad)
{
    selectPad (pad);
    juce::PopupMenu menu;
    const bool hasSample = kit != nullptr && kit->pads[(size_t) pad] != nullptr;
    const bool modified = kit != nullptr && kit->isPadModified (pad);
    menu.addSectionHeader ("Pad " + juce::String (pad + 1));
    menu.addItem ("Revert to the kit's sound", modified, false, [this, pad] { processor.revertPad (pad); });
    menu.addItem ("Clear pad", hasSample, false, [this, pad] { processor.clearPad (pad); });
    menu.addSeparator();
    menu.addItem ("Show in Finder", hasSample, false, [f = hasSample ? kit->pads[(size_t) pad]->file : juce::File()] { f.revealToUser(); });
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (pads[(size_t) pad].get()));
}

bool SFMPlayerEditor::shouldDropFilesWhenDraggedExternally (const juce::DragAndDropTarget::SourceDetails& details,
                                                             juce::StringArray& files, bool& canMoveFiles)
{
    // a sound or pad dragged out of the window becomes a file drag (e.g. into a DAW or Finder)
    const auto d = details.description.toString();
    canMoveFiles = false;
    if (d.startsWith ("sound:"))
        files.add (d.fromFirstOccurrenceOf (":", false, false));
    else if (d.startsWith ("pad:") && kit != nullptr)
        if (auto f = kit->padFile (d.fromFirstOccurrenceOf (":", false, false).getIntValue()); f.existsAsFile())
            files.add (f.getFullPathName());
    return ! files.isEmpty();
}

//==============================================================================
bool SFMPlayerEditor::keyPressed (const juce::KeyPress& key)
{
    if (packBrowser.isVisible() || browser.isTyping())
        return false;

    if (key.getModifiers().isCommandDown() && (key.getKeyCode() == 'S' || key.getKeyCode() == 's'))
    {
        saveKit (key.getModifiers().isShiftDown());
        return true;
    }
    if (key.getModifiers().isCommandDown())
        return false;

    const auto c = juce::CharacterFunctions::toLowerCase (key.getTextCharacter());
    if (c == '[') { processor.stepKit (-1); return true; }
    if (c == ']') { processor.stepKit (1);  return true; }
    if (c == 'p') { packBrowser.open();     return true; }
    if (juce::String (padKeys).containsChar (c) && c != 0)
        return true;   // handled in keyStateChanged (no auto-repeat)
    return false;
}

bool SFMPlayerEditor::keyStateChanged (bool)
{
    if (packBrowser.isVisible() || browser.isTyping())
        return false;

    // Cmd+key is a menu shortcut (Cmd+Q, Cmd+W...): don't play the pad and don't swallow the event
    const bool command = juce::ModifierKeys::currentModifiers.isCommandDown();

    bool used = false;
    for (int i = 0; i < sfm::numPads; ++i)
    {
        const bool down = juce::KeyPress::isKeyCurrentlyDown (padKeys[i]);
        if (down && ! keyDown[(size_t) i] && ! command)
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

    // a soft wash of the pack's colours behind the kit title
    if (headerArt && headerArt->thumb.isValid())
    {
        const auto x = (float) kitTitleArea.getX();
        auto wash = headerArt->base.getBrightness() > 0.12f ? headerArt->base : headerArt->accent;
        juce::ColourGradient gradient (wash.withAlpha (0.0f), x - 80.0f, 0.0f,
                                       wash.withAlpha (0.0f), x + 560.0f, 0.0f, false);
        gradient.addColour (0.15, wash.withAlpha (0.28f));
        gradient.addColour (0.55, headerArt->accent.withAlpha (0.07f));
        g.setGradientFill (gradient);
        g.fillRect (topBar.withLeft (kitTitleArea.getX() - 80));
    }

    // wordmark
    auto bar = topBar.reduced (18, 0);
    g.setColour (accentNow);
    g.fillEllipse (juce::Rectangle<float> (10.0f, 10.0f).withCentre ({ (float) bar.getX() + 5.0f, (float) bar.getCentreY() }));
    g.setColour (colours::text);
    g.setFont (font (15.0f, true));
    g.drawText ("SFM PLAYER", bar.withTrimmedLeft (18).removeFromLeft (120), juce::Justification::centredLeft);

    // current kit, with the pack cover
    if (kit != nullptr)
    {
        auto t = kitTitleArea;
        if (headerArt && headerArt->thumb.isValid())
        {
            auto cover = t.removeFromLeft (t.getHeight()).toFloat();
            headerCover = cover.toNearestInt();
            t.removeFromLeft (12);
            juce::Path clip;
            clip.addRoundedRectangle (cover, 5.0f);
            const juce::Graphics::ScopedSaveState state (g);
            g.reduceClipRegion (clip);
            g.setOpacity (1.0f);
            g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
            g.drawImage (headerArt->thumb, cover);
        }
        g.setColour (colours::dim);
        g.setFont (font (11.0f, true));
        auto packLine = t.removeFromTop (t.getHeight() / 2).withTrimmedBottom (1);
        g.drawText (kit->packName.toUpperCase(), packLine, juce::Justification::bottomLeft, true);
        if (kit->isModified())
        {
            const int x = packLine.getX() + (int) juce::GlyphArrangement::getStringWidth (font (11.0f, true), kit->packName.toUpperCase()) + 8;
            g.setColour (findColour (ui::accentColourId));
            g.drawText ("EDITED", packLine.withLeft (x), juce::Justification::bottomLeft, false);
        }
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

    if (kit != nullptr && processor.getMissingSamples() > 0)
    {
        g.setColour (juce::Colour (0xffffb340));
        g.setFont (font (11.0f));
        g.drawText (juce::String (processor.getMissingSamples()) + " samples of this kit could not be found (moved or renamed?)",
                    padArea.withY (padArea.getBottom() - 2).withHeight (14), juce::Justification::centredRight);
    }
    else if (kit != nullptr && kit->numSkipped > 0)
    {
        g.setColour (colours::faint);
        g.setFont (font (11.0f));
        g.drawText (juce::String (kit->numSkipped) + " more samples in this kit don't fit on 16 pads",
                    padArea.withY (padArea.getBottom() - 2).withHeight (14), juce::Justification::centredRight);
    }
}

void SFMPlayerEditor::mouseDown (const juce::MouseEvent& e)
{
    if (headerCover.contains (e.getPosition()))
        packBrowser.open();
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
    {
        // Revert sits right after the kit name (inside the title area, so the name never gets squeezed)
        const int coverW = (headerArt && headerArt->thumb.isValid()) ? kitTitleArea.getHeight() + 12 : 0;
        const int nameW = kit != nullptr ? (int) juce::GlyphArrangement::getStringWidth (ui::font (17.0f, true), kit->name) : 0;
        const int x = juce::jmin (kitTitleArea.getX() + coverW + nameW + 14, kitTitleArea.getRight() - 126);
        saveButton.setBounds (x, kitTitleArea.getBottom() - 25, 56, 24);
        revertButton.setBounds (x + 62, kitTitleArea.getBottom() - 25, 64, 24);
    }

    r = r.reduced (16, 0).withTrimmedTop (16).withTrimmedBottom (16);   // same 16px margin on all sides of the content
    packBrowser.setBounds (getLocalBounds().withTrimmedTop (topBar.getBottom()));
    {
        // the sidebar gives up its bottom edge to the update button while there is one
        auto side = r.removeFromLeft (260);
        if (updateButton.isVisible())
        {
            updateButton.setBounds (side.removeFromBottom (32));
            side.removeFromBottom (10);
        }
        browser.setBounds (side);
    }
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
