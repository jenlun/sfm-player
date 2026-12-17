#pragma once

#include <juce_events/juce_events.h>

/** Checks GitHub for a newer release, downloads its installer (.pkg), verifies the checksum from the
    release's SHA256SUMS.txt and opens it. One instance per process (use it through a
    juce::SharedResourcePointer), so several plugin instances share one check and one download.
    Listeners are told about every state change on the message thread. */
class Updater : public juce::ChangeBroadcaster,
                private juce::Thread,
                private juce::AsyncUpdater
{
public:
    enum class State { idle, checking, upToDate, available, downloading, ready, failed };

    struct Release
    {
        juce::String version, pageUrl, pkgUrl, pkgName, sumsUrl;
        bool isValid() const   { return version.isNotEmpty() && pkgUrl.isNotEmpty(); }
    };

    Updater();
    ~Updater() override;

    /** Checks unless automatic checks are off or the last check was recent. Shows a previously
        found update right away. */
    void checkAutomatically();
    /** Checks now (from the menu): the result is reported even when there is no update. */
    void checkNow();

    /** Downloads the update, verifies it and leaves it in State::ready. */
    void download();
    /** Opens the downloaded installer. */
    bool openInstaller();
    void skipVersion();
    /** After a result was shown: back to State::available if a newer release is known, else idle. */
    void reset();

    State getState() const;
    Release getRelease() const;
    juce::String getError() const;
    float getProgress() const          { return progress.load(); }
    bool wasManualCheck() const        { return manual.load(); }

    bool isAutomatic() const;
    void setAutomatic (bool);

    static juce::String currentVersion();
    /** -1, 0 or 1 by numeric major.minor.patch comparison ("v" prefix allowed). */
    static int compareVersions (const juce::String& a, const juce::String& b);

private:
    void run() override;
    void handleAsyncUpdate() override   { sendChangeMessage(); }
    void setState (State, const juce::String& error = {});
    bool fetchLatest (Release&, juce::String& error);
    bool downloadAndVerify (const Release&, juce::File& out, juce::String& error);
    void remember (const Release&);
    Release remembered() const;

    enum class Job { none, check, download };

    mutable juce::CriticalSection lock;
    State state = State::idle;
    Release release;
    juce::String error;
    juce::File installer;
    Job job = Job::none;
    std::atomic<float> progress { 0.0f };
    std::atomic<bool> manual { false };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Updater)
};
