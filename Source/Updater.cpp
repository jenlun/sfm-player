#include "Updater.h"

#include <juce_cryptography/juce_cryptography.h>
#include <juce_data_structures/juce_data_structures.h>

namespace
{
    constexpr const char* latestReleaseApi = "https://api.github.com/repos/jenlun/sfm-player/releases/latest";
    const auto checkInterval = juce::RelativeTime::hours (20);

    // settings keys
    constexpr const char* kAutomatic = "updateCheckAutomatic";
    constexpr const char* kLastCheck = "updateLastCheck";
    constexpr const char* kSkipped   = "updateSkippedVersion";
    constexpr const char* kRelease   = "updateRelease";

    bool isTestRun()
    {
        return juce::SystemStats::getEnvironmentVariable ("SFM_SNAPSHOT", {}).isNotEmpty();
    }

    /** The updater keeps its own small settings file: the processors write theirs as a whole,
        so sharing one file would let them overwrite each other's keys. */
    juce::PropertiesFile& settings()
    {
        static juce::PropertiesFile file ([]
        {
            juce::PropertiesFile::Options o;
            o.applicationName = isTestRun() ? "SFM Player Test Updates" : "SFM Player Updates";
            o.folderName = "SFM Player";
            o.filenameSuffix = ".settings";
            o.osxLibrarySubFolder = "Application Support";
            o.millisecondsBeforeSaving = 0;
            return o;
        }());
        return file;
    }

    std::unique_ptr<juce::InputStream> open (const juce::URL& url, juce::String& error, int timeoutMs = 15000)
    {
        int status = 0;
        auto stream = url.createInputStream (juce::URL::InputStreamOptions (juce::URL::ParameterHandling::inAddress)
                                                 .withConnectionTimeoutMs (timeoutMs)
                                                 .withNumRedirectsToFollow (5)
                                                 .withStatusCode (&status)
                                                 .withExtraHeaders ("Accept: application/vnd.github+json\r\n"
                                                                    "User-Agent: SFM-Player-Updater"));
        if (stream == nullptr)
            error = "Could not connect to GitHub. Check your internet connection.";
        else if (status != 0 && status != 200)
        {
            error = "GitHub answered with HTTP " + juce::String (status) + ".";
            stream.reset();
        }
        return stream;
    }
}

//==============================================================================
Updater::Updater() : juce::Thread ("SFM Player updater")
{
    release = remembered();
}

Updater::~Updater()
{
    cancelPendingUpdate();
    stopThread (4000);
}

juce::String Updater::currentVersion()
{
    // SFM_FAKE_VERSION lets you test the update flow against the real latest release
    auto fake = juce::SystemStats::getEnvironmentVariable ("SFM_FAKE_VERSION", {});
    return fake.isNotEmpty() ? fake : juce::String (JucePlugin_VersionString);
}

int Updater::compareVersions (const juce::String& a, const juce::String& b)
{
    auto parts = [] (const juce::String& v)
    {
        auto s = v.trim().trimCharactersAtStart ("vV").upToFirstOccurrenceOf ("-", false, false);
        std::array<int, 3> n {};
        auto tokens = juce::StringArray::fromTokens (s, ".", {});
        for (int i = 0; i < 3 && i < tokens.size(); ++i)
            n[(size_t) i] = tokens[i].getIntValue();
        return n;
    };
    const auto x = parts (a), y = parts (b);
    return x < y ? -1 : (y < x ? 1 : 0);
}

//==============================================================================
Updater::State Updater::getState() const      { const juce::ScopedLock sl (lock); return state; }
Updater::Release Updater::getRelease() const  { const juce::ScopedLock sl (lock); return release; }
juce::String Updater::getError() const        { const juce::ScopedLock sl (lock); return error; }

bool Updater::isAutomatic() const             { return settings().getBoolValue (kAutomatic, true); }
void Updater::setAutomatic (bool on)          { settings().setValue (kAutomatic, on); }

void Updater::setState (State s, const juce::String& e)
{
    {
        const juce::ScopedLock sl (lock);
        state = s;
        error = e;
    }
    triggerAsyncUpdate();
}

void Updater::checkAutomatically()
{
    if (isTestRun() && juce::SystemStats::getEnvironmentVariable ("SFM_FAKE_VERSION", {}).isEmpty())
        return;   // UI snapshots stay offline

    if (getState() != State::idle)
        return;

    // an update found on an earlier run shows right away
    const auto skipped = settings().getValue (kSkipped);
    if (release.isValid() && compareVersions (release.version, currentVersion()) > 0 && release.version != skipped)
        setState (State::available);

    if (! isAutomatic())
        return;
    const auto last = juce::Time (settings().getValue (kLastCheck).getLargeIntValue());
    if (juce::Time::getCurrentTime() - last < checkInterval || isThreadRunning())
        return;

    // checks quietly: the state only changes if a (new) update turns up
    manual = false;
    job = Job::check;
    startThread();
}

void Updater::checkNow()
{
    if (isThreadRunning())
        return;
    manual = true;
    job = Job::check;
    setState (State::checking);
    startThread();
}

void Updater::download()
{
    if (isThreadRunning() || ! getRelease().isValid())
        return;
    progress = 0.0f;
    job = Job::download;
    setState (State::downloading);
    startThread();
}

void Updater::skipVersion()
{
    settings().setValue (kSkipped, getRelease().version);
    setState (State::idle);
}

void Updater::reset()
{
    if (isThreadRunning())
        return;
    const auto r = getRelease();
    setState (r.isValid() && compareVersions (r.version, currentVersion()) > 0
                  && r.version != settings().getValue (kSkipped)
              ? State::available : State::idle);
}

bool Updater::openInstaller()
{
    juce::File f;
    {
        const juce::ScopedLock sl (lock);
        f = installer;
    }
    return f.existsAsFile() && f.startAsProcess();
}

//==============================================================================
void Updater::run()
{
    if (job == Job::check)
    {
        Release latest;
        juce::String err;
        const bool ok = fetchLatest (latest, err);
        if (threadShouldExit())
            return;
        if (! ok)
        {
            if (manual)
                setState (State::failed, err);   // automatic checks fail quietly
            return;
        }

        settings().setValue (kLastCheck, juce::String (juce::Time::getCurrentTime().toMilliseconds()));
        remember (latest);
        {
            const juce::ScopedLock sl (lock);
            release = latest;
        }
        const bool newer = compareVersions (latest.version, currentVersion()) > 0;
        if (newer && (manual || latest.version != settings().getValue (kSkipped)))
            setState (State::available);
        else if (manual)
            setState (State::upToDate);
        else if (! newer)
            setState (State::idle);   // e.g. a remembered update that has since been installed
        else
            triggerAsyncUpdate();
    }
    else if (job == Job::download)
    {
        juce::File out;
        juce::String err;
        if (downloadAndVerify (getRelease(), out, err))
        {
            {
                const juce::ScopedLock sl (lock);
                installer = out;
            }
            setState (State::ready);
        }
        else if (! threadShouldExit())
        {
            setState (State::failed, err);
        }
    }
}

bool Updater::fetchLatest (Release& r, juce::String& err)
{
    auto stream = open (juce::URL (latestReleaseApi), err);
    if (stream == nullptr)
        return false;

    const auto json = juce::JSON::parse (stream->readEntireStreamAsString());
    if (! json.isObject())
    {
        err = "Unexpected answer from GitHub.";
        return false;
    }

    r.version = json["tag_name"].toString().trimCharactersAtStart ("vV");
    r.pageUrl = json["html_url"].toString();
    if (auto* assets = json["assets"].getArray())
    {
        for (auto& a : *assets)
        {
            const auto name = a["name"].toString();
            const auto url = a["browser_download_url"].toString();
            if (name.endsWithIgnoreCase (".pkg"))      { r.pkgName = name; r.pkgUrl = url; }
            else if (name == "SHA256SUMS.txt")         r.sumsUrl = url;
        }
    }

    if (! r.isValid())
    {
        err = "The latest release has no installer.";
        return false;
    }
    return true;
}

bool Updater::downloadAndVerify (const Release& r, juce::File& out, juce::String& err)
{
    // the expected checksum first, so a broken release never gets as far as the installer
    juce::String expected;
    if (r.sumsUrl.isNotEmpty())
    {
        if (auto sums = open (juce::URL (r.sumsUrl), err))
        {
            for (auto& line : juce::StringArray::fromLines (sums->readEntireStreamAsString()))
            {
                auto name = line.fromFirstOccurrenceOf (" ", false, false).trim();
                if (name.startsWith ("*")) name = name.substring (1);
                if (name.startsWith ("./")) name = name.substring (2);
                if (name == r.pkgName)
                    expected = line.upToFirstOccurrenceOf (" ", false, false).trim().toLowerCase();
            }
        }
    }
    if (expected.length() != 64)
    {
        err = "Could not get the installer's checksum, so it was not downloaded.";
        return false;
    }

    auto stream = open (juce::URL (r.pkgUrl), err, 30000);
    if (stream == nullptr)
        return false;

    auto dir = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("SFM Player Update");
    dir.deleteRecursively();
    dir.createDirectory();
    out = dir.getChildFile (juce::File::createLegalFileName (r.pkgName));

    {
        juce::FileOutputStream file (out);
        if (! file.openedOk())
        {
            err = "Could not write " + out.getFullPathName();
            return false;
        }
        const auto total = stream->getTotalLength();
        juce::HeapBlock<char> buffer (65536);
        juce::int64 done = 0;
        while (! stream->isExhausted())
        {
            if (threadShouldExit())
                return false;
            const auto n = stream->read (buffer, 65536);
            if (n <= 0)
                break;
            if (! file.write (buffer, (size_t) n))
            {
                err = "Could not write the installer (disk full?).";
                return false;
            }
            done += n;
            if (total > 0)
            {
                progress = (float) done / (float) total;
                triggerAsyncUpdate();
            }
        }
        if (total > 0 && done != total)
        {
            err = "The download was interrupted.";
            return false;
        }
    }

    const auto actual = juce::SHA256 (out).toHexString().toLowerCase();
    if (actual != expected)
    {
        out.deleteFile();
        err = "The downloaded installer is damaged (checksum mismatch). Please try again.";
        return false;
    }
    return true;
}

//==============================================================================
void Updater::remember (const Release& r)
{
    juce::DynamicObject::Ptr o = new juce::DynamicObject();
    o->setProperty ("version", r.version);
    o->setProperty ("page", r.pageUrl);
    o->setProperty ("pkg", r.pkgUrl);
    o->setProperty ("pkgName", r.pkgName);
    o->setProperty ("sums", r.sumsUrl);
    settings().setValue (kRelease, juce::JSON::toString (juce::var (o.get()), true));
}

Updater::Release Updater::remembered() const
{
    const auto v = juce::JSON::parse (settings().getValue (kRelease));
    Release r;
    if (v.isObject())
    {
        r.version = v["version"].toString();
        r.pageUrl = v["page"].toString();
        r.pkgUrl  = v["pkg"].toString();
        r.pkgName = v["pkgName"].toString();
        r.sumsUrl = v["sums"].toString();
    }
    return r;
}
