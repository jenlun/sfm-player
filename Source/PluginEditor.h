#pragma once

#include <juce_gui_extra/juce_gui_extra.h>
#include "PluginProcessor.h"
#include "PackArt.h"
#include "Updater.h"

namespace ui
{
    namespace colours
    {
        const juce::Colour background { 0xff141518 };
        const juce::Colour panel      { 0xff1c1e22 };
        const juce::Colour raised     { 0xff25282d };
        const juce::Colour outline    { 0xff32363c };
        const juce::Colour text       { 0xffe8e9eb };
        const juce::Colour dim        { 0xff8b9099 };
        const juce::Colour faint      { 0xff5a5f68 };
        const juce::Colour accent     { 0xffff7a3d };
    }

    /** Colour id for the UI accent, which follows the selected pack's artwork. */
    constexpr int accentColourId = 0x7a00001;

    juce::Colour familyColour (sfm::Family);
    juce::Font font (float height, bool bold = false);

    class LookAndFeel : public juce::LookAndFeel_V4
    {
    public:
        LookAndFeel();
        void setAccent (juce::Colour);
        void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos,
                               float startAngle, float endAngle, juce::Slider&) override;
        void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool over, bool down) override;
        juce::Font getTextButtonFont (juce::TextButton&, int) override       { return font (13.0f); }
        juce::Font getComboBoxFont (juce::ComboBox&) override                 { return font (13.0f); }
        juce::Font getPopupMenuFont() override                                { return font (14.0f); }
        juce::Label* createSliderTextBox (juce::Slider&) override;
        void drawComboBox (juce::Graphics&, int w, int h, bool down, int bx, int by, int bw, int bh, juce::ComboBox&) override;
    };

    /** Drag descriptions: "sound:<path>" from the sound list, "pad:<index>" from a pad. */
    namespace drag
    {
        inline juce::String sound (const juce::File& f)   { return "sound:" + f.getFullPathName(); }
        inline juce::String pad (int index)                { return "pad:" + juce::String (index); }
    }

    /** One drum pad. Accepts sounds from the list, other pads and audio files from Finder. */
    class Pad : public juce::Component,
                public juce::SettableTooltipClient,
                public juce::DragAndDropTarget,
                public juce::FileDragAndDropTarget
    {
    public:
        explicit Pad (int index);
        void setSample (const sfm::PadSample*, const juce::String& noteName, const juce::String& keyHint, bool modified);
        void setSelected (bool);
        void hit (float velocity);
        bool decayFlash();   // returns true if it needs a repaint

        std::function<void (int pad, float velocity)> onPress;
        std::function<void (int pad, const juce::StringArray& files)> onDropFiles;
        std::function<void (int from, int to, bool copy)> onDropPad;
        std::function<void (int pad)> onMenu;

        void paint (juce::Graphics&) override;
        void mouseDown (const juce::MouseEvent&) override;
        void mouseDrag (const juce::MouseEvent&) override;

        bool isInterestedInDragSource (const SourceDetails&) override;
        void itemDragEnter (const SourceDetails&) override   { setDropHover (true); }
        void itemDragExit (const SourceDetails&) override    { setDropHover (false); }
        void itemDropped (const SourceDetails&) override;
        bool isInterestedInFileDrag (const juce::StringArray&) override;
        void fileDragEnter (const juce::StringArray&, int, int) override { setDropHover (true); }
        void fileDragExit (const juce::StringArray&) override            { setDropHover (false); }
        void filesDropped (const juce::StringArray&, int, int) override;

    private:
        void setDropHover (bool h)  { if (h != dropHover) { dropHover = h; repaint(); } }

        const int index;
        const sfm::PadSample* sample = nullptr;
        juce::String noteName, keyHint;
        bool selected = false, dragged = false, modified = false, dropHover = false;
        float flash = 0.0f;
    };

    /** Waveform of the selected pad, with the decay setting drawn on top. */
    class Waveform : public juce::Component
    {
    public:
        void setSample (const sfm::PadSample* s)  { sample = s; repaint(); }
        void setDecay (float d)                    { if (d != decay) { decay = d; repaint(); } }
        std::function<void()> onClick;
        void paint (juce::Graphics&) override;
        void mouseDown (const juce::MouseEvent&) override { if (onClick) onClick(); }
    private:
        const sfm::PadSample* sample = nullptr;
        float decay = 1.0f;
    };

    /** Rotary knob with a caption above and the value below. */
    class Knob : public juce::Component
    {
    public:
        Knob (const juce::String& caption, bool bipolar = false);
        juce::Slider slider;
        void resized() override;
        void paint (juce::Graphics&) override;
    private:
        juce::String caption;
    };

    /** Small light that blinks on incoming MIDI. */
    class MidiLight : public juce::Component, public juce::SettableTooltipClient
    {
    public:
        void blink()            { level = 1.0f; repaint(); }
        void tick()             { if (level > 0.0f) { level = level < 0.05f ? 0.0f : level * 0.75f; repaint(); } }
        void paint (juce::Graphics&) override;
    private:
        float level = 0.0f;
    };

    /** Draws an image scaled to fill the area, cropping what overflows. */
    void drawImageFill (juce::Graphics&, const juce::Image&, juce::Rectangle<float> area, float opacity = 1.0f);

    /** Sidebar: the current pack as a banner, and below it either its kits or its individual sounds,
        over a blurred copy of the cover. Selecting a kit loads it right away, so arrow keys audition kits;
        sounds play when selected and can be dragged onto pads. */
    class Browser : public juce::Component
    {
    public:
        Browser (SFMPlayerProcessor&, ArtCache&);
        void refresh();
        void focusKits()        { (mode == Mode::kits ? (juce::Component&) kitList : (juce::Component&) soundList).grabKeyboardFocus(); }
        bool isTyping() const   { return search.hasKeyboardFocus (true); }
        std::function<void()> onChooseFolder, onBrowsePacks;
        std::function<void (const juce::File&)> onPreview, onAssign;
        std::function<int()> getTargetPad;
        std::function<void (const sfm::KitRef&)> onKitMenu;
        void showSounds()       { setMode (Mode::sounds); }

        void paint (juce::Graphics&) override;
        void resized() override;
        void mouseDown (const juce::MouseEvent&) override;
        void mouseMove (const juce::MouseEvent&) override;
        void mouseExit (const juce::MouseEvent&) override;

    private:
        struct KitModel : juce::ListBoxModel
        {
            explicit KitModel (Browser& b) : owner (b) {}
            int getNumRows() override;
            void paintListBoxItem (int row, juce::Graphics&, int w, int h, bool selected) override;
            void selectedRowsChanged (int row) override;
            void listBoxItemClicked (int row, const juce::MouseEvent&) override;
            Browser& owner;
        };

        struct SoundModel : juce::ListBoxModel
        {
            explicit SoundModel (Browser& b) : owner (b) {}
            int getNumRows() override;
            void paintListBoxItem (int row, juce::Graphics&, int w, int h, bool selected) override;
            void selectedRowsChanged (int row) override;
            void listBoxItemClicked (int row, const juce::MouseEvent&) override;
            void returnKeyPressed (int row) override;
            juce::var getDragSourceDescription (const juce::SparseSet<int>& rows) override;
            juce::String getTooltipForRow (int row) override;
            Browser& owner;
            int lastRow = -1;
            juce::uint32 lastTime = 0;
        };

        enum class Mode { kits, sounds };
        void setMode (Mode);
        void ensureSoundIndex();
        void refilterSounds();
        int layoutChips (juce::Rectangle<int> area);
        const sfm::SoundRef* soundAt (int row) const;
        const sfm::Pack* shownPackPtr() const;
        void previewRow (int row);

        SFMPlayerProcessor& processor;
        ArtCache& art;
        KitModel kitModel { *this };
        SoundModel soundModel { *this };
        juce::ListBox kitList { "Kits", &kitModel }, soundList { "Sounds", &soundModel };
        juce::TextEditor search;
        juce::TextButton chooseButton { "Choose sample folder..." };
        int shownPack = -1;
        bool syncing = false, bannerHover = false;
        Mode mode = Mode::kits;
        juce::Rectangle<int> banner, tabsArea, kitsTab, soundsTab, hintArea;

        std::map<juce::String, sfm::SoundIndex> soundIndexes;   // per pack folder, scanned on first use
        const sfm::SoundIndex* sounds = nullptr;
        juce::String soundsPack, category;
        std::vector<int> visibleSounds;
        std::vector<std::pair<juce::Rectangle<int>, juce::String>> chips;   // "" = all
    };

    /** Full-window wall of pack covers for picking a pack. Scales to many packs: type to filter,
        arrows + Enter to pick, Esc to close. The backdrop takes on the hovered pack's artwork. */
    class PackBrowser : public juce::Component, private juce::KeyListener
    {
    public:
        PackBrowser (SFMPlayerProcessor&, ArtCache&);
        void open();
        void close();
        std::function<void (int packIndex)> onPick;
        std::function<void()> onClose;

        void paint (juce::Graphics&) override;
        void resized() override;

    private:
        struct Wall : juce::Component
        {
            explicit Wall (PackBrowser& b) : owner (b) { setMouseClickGrabsKeyboardFocus (false); }
            static constexpr int gap = 18, caption = 42, targetTile = 150;
            void layout (int width);
            juce::Rectangle<int> tileBounds (int i) const;
            int indexAt (juce::Point<int>) const;
            void paint (juce::Graphics&) override;
            void mouseDown (const juce::MouseEvent&) override;
            void mouseMove (const juce::MouseEvent&) override;
            void mouseExit (const juce::MouseEvent&) override;
            PackBrowser& owner;
            int columns = 1, tile = targetTile;
        };

        bool keyPressed (const juce::KeyPress&, juce::Component*) override;
        void refilter();
        void moveHighlight (int delta);
        void ensureVisible (int i);
        void pick (int visibleIndex);
        void setHover (int i);
        int focusPack() const;

        SFMPlayerProcessor& processor;
        ArtCache& art;
        juce::TextEditor filter;
        Wall wall { *this };
        juce::Viewport view;
        juce::TextButton done { "Done" };
        std::vector<int> visible;
        int highlight = -1, hover = -1;
        juce::Rectangle<int> titleArea;
    };
}

//==============================================================================
class SFMPlayerEditor : public juce::AudioProcessorEditor,
                        public juce::DragAndDropContainer,
                        private juce::ChangeListener,
                        private juce::Timer
{
public:
    explicit SFMPlayerEditor (SFMPlayerProcessor&);
    ~SFMPlayerEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    bool keyPressed (const juce::KeyPress&) override;
    bool keyStateChanged (bool isKeyDown) override;
    void mouseDown (const juce::MouseEvent&) override;

protected:
    bool shouldDropFilesWhenDraggedExternally (const juce::DragAndDropTarget::SourceDetails&,
                                                juce::StringArray& files, bool& canMoveFiles) override;

private:
    void showPadMenu (int pad);
    void saveKit (bool askForName);
    void askForName (const juce::String& title, const juce::String& message, const juce::String& initial,
                     const juce::String& okText, std::function<void (const juce::String&)> onOk);
    void showUserKitMenu (const sfm::KitRef&);
    void dropFilesOnPads (int pad, const juce::StringArray& files);
    void changeListenerCallback (juce::ChangeBroadcaster*) override;
    void timerCallback() override;
    void refreshKit();
    void selectPad (int pad);
    void chooseLibraryFolder();
    void showLibraryMenu();
    void updatePackArt();
    void applyAccent (juce::Colour);
    void updateUpdateButton();
    void showUpdateDialog();
    void handleUpdateResult();

    SFMPlayerProcessor& processor;
    ui::LookAndFeel lookAndFeel;
    juce::TooltipWindow tooltips { this, 600 };
    ui::ArtCache artCache;
    std::optional<ui::PackArt> headerArt;
    juce::Colour accentNow { ui::colours::accent }, accentTarget { ui::colours::accent };

    std::shared_ptr<const sfm::KitData> kit;   // keeps the pad samples alive while shown
    ui::Browser browser;
    ui::PackBrowser packBrowser;
    std::array<std::unique_ptr<ui::Pad>, sfm::numPads> pads;
    int selectedPad = 0;

    // top bar
    juce::TextButton libraryButton, prevKit { "<" }, nextKit { ">" }, audioButton { "Audio/MIDI" }, revertButton { "Revert" }, saveButton { "Save" };
    std::unique_ptr<juce::AlertWindow> dialog;
    ui::MidiLight midiLight;
    juce::SharedResourcePointer<Updater> updater;
    juce::TextButton updateButton;
    bool awaitingUpdateResult = false;   // this window asked for the check/download, so it reports the outcome
    juce::ComboBox channelBox, baseNoteBox;

    // inspector
    ui::Waveform waveform;
    ui::Knob level { "LEVEL" }, pan { "PAN", true }, tune { "TUNE", true }, decay { "DECAY" };
    juce::ComboBox chokeBox;
    ui::Knob velSens { "VELOCITY" }, master { "MASTER" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> levelAtt, panAtt, tuneAtt, decayAtt, velAtt, masterAtt;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> chokeAtt;

    std::array<uint32_t, sfm::numPads> lastHits {};
    uint32_t lastMidi = 0;
    std::array<bool, sfm::numPads> keyDown {};
    int midiPollCountdown = 0;
    std::unique_ptr<juce::FileChooser> chooser;
    juce::Rectangle<int> topBar, padArea, inspectorArea, kitTitleArea, headerCover;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SFMPlayerEditor)
};
