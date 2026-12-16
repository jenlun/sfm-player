#include "PackArt.h"

namespace ui
{

static juce::Image scaleTo (const juce::Image& src, int size)
{
    juce::Image out (juce::Image::ARGB, size, size, true, juce::SoftwareImageType());
    juce::Graphics g (out);
    g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
    g.drawImage (src, 0, 0, size, size, 0, 0, src.getWidth(), src.getHeight());
    return out;
}

/** Shrink, then blur; drawn scaled up it gives a soft wash of the cover. */
static juce::Image makeBackdrop (const juce::Image& thumb)
{
    auto small = scaleTo (scaleTo (scaleTo (thumb, 128), 64), 40);
    juce::ImageConvolutionKernel kernel (9);
    kernel.createGaussianBlur (3.0f);
    for (int pass = 0; pass < 2; ++pass)
    {
        juce::Image blurred (juce::Image::ARGB, small.getWidth(), small.getHeight(), true, juce::SoftwareImageType());
        kernel.applyToImage (blurred, small, small.getBounds());
        small = blurred;
    }
    return small;
}


ArtCache::ArtCache() : juce::Thread ("SFM Player artwork")
{
    startThread (juce::Thread::Priority::low);
}

ArtCache::~ArtCache()
{
    signalThreadShouldExit();
    wake.signal();
    stopThread (4000);
}

static PackArt makeUserKitsArt()
{
    // a cover for "My Kits": a 4x4 pad grid in the instrument colours
    PackArt art;
    const int size = ArtCache::thumbSize;
    art.thumb = juce::Image (juce::Image::ARGB, size, size, true, juce::SoftwareImageType());
    {
        juce::Graphics g (art.thumb);
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff2a2d34), 0, 0, juce::Colour (0xff15161a), 0, (float) size, false));
        g.fillAll();

        const juce::Colour padColours[] = { juce::Colour (0xffff6a48), juce::Colour (0xffffb340), juce::Colour (0xfff5d44a),
                                            juce::Colour (0xff5fd38d), juce::Colour (0xff45c8e6), juce::Colour (0xff6b95ff),
                                            juce::Colour (0xffb784ff), juce::Colour (0xffff63a8) };
        const float margin = size * 0.12f, gap = size * 0.035f;
        const float grid = size - 2.0f * margin;
        const float cell = (grid - 3.0f * gap) / 4.0f;
        const float top = size * 0.36f;
        const float cellH = (size - margin - top - 3.0f * gap) / 4.0f;
        for (int i = 0; i < 16; ++i)
        {
            const int col = i % 4, row = i / 4;
            const auto c = padColours[(size_t) ((col + row * 3) % 8)];
            g.setColour (c.withAlpha ((i * 7) % 5 == 0 ? 0.95f : 0.35f));
            g.fillRoundedRectangle (margin + col * (cell + gap), top + row * (cellH + gap), cell, cellH, size * 0.02f);
        }

        g.setColour (juce::Colours::white);
        g.setFont (juce::Font (juce::FontOptions (size * 0.13f, juce::Font::bold)));
        g.drawText ("MY KITS", juce::Rectangle<float> (margin, margin * 0.8f, grid, size * 0.18f), juce::Justification::centredLeft);
    }
    art.blurred = makeBackdrop (art.thumb);
    art.accent = juce::Colour (0xffff7a3d);
    art.base = juce::Colour (0xff2a2d34);
    return art;
}

std::optional<PackArt> ArtCache::get (const juce::File& packFolder)
{
    const auto key = packFolder.getFullPathName();
    const juce::ScopedLock sl (lock);

    if (packFolder == userKitsFolder && loaded.find (key) == loaded.end())
        loaded[key] = makeUserKitsArt();

    if (auto it = loaded.find (key); it != loaded.end())
        return it->second;

    if (! queue.contains (key))
    {
        queue.add (key);
        wake.signal();
    }
    return std::nullopt;
}

juce::File ArtCache::findArtwork (const juce::File& packFolder)
{
    const juce::String pattern = "*.jpg;*.jpeg;*.png";
    auto docs = packFolder.getChildFile ("Docs").findChildFiles (juce::File::findFiles, false, pattern);

    for (auto& f : docs)
        if (f.getFileNameWithoutExtension().containsIgnoreCase ("art"))
            return f;
    if (! docs.isEmpty())
        return docs.getFirst();

    auto top = packFolder.findChildFiles (juce::File::findFiles, false, pattern);
    return top.isEmpty() ? juce::File() : top.getFirst();
}

void ArtCache::run()
{
    while (! threadShouldExit())
    {
        juce::String key;
        {
            const juce::ScopedLock sl (lock);
            if (! queue.isEmpty())
            {
                key = queue[0];
                queue.remove (0);
            }
        }

        if (key.isEmpty())
        {
            wake.wait (-1);
            continue;
        }

        auto art = load (juce::File (key));
        {
            const juce::ScopedLock sl (lock);
            loaded[key] = art;
        }
        sendChangeMessage();
    }
}

PackArt ArtCache::load (const juce::File& packFolder)
{
    PackArt art;
    const auto source = findArtwork (packFolder);
    if (! source.existsAsFile())
        return art;

    // disk cache keyed on path + modification time + size
    const auto cacheDir = juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory)
                              .getChildFile ("Caches").getChildFile ("SFM Player").getChildFile ("art");
    const auto key = source.getFullPathName() + "|" + juce::String (source.getLastModificationTime().toMilliseconds())
                   + "|" + juce::String (source.getSize()) + "|" + juce::String (thumbSize);
    const auto cached = cacheDir.getChildFile (juce::String::toHexString (key.hashCode64()) + ".png");

    if (cached.existsAsFile())
        art.thumb = juce::ImageFileFormat::loadFrom (cached);

    if (! art.thumb.isValid())
    {
        auto image = juce::ImageFileFormat::loadFrom (source);
        if (! image.isValid())
            return art;

        // centre-crop to a square, then halve repeatedly for a clean downscale
        const int side = juce::jmin (image.getWidth(), image.getHeight());
        image = image.getClippedImage ({ (image.getWidth() - side) / 2, (image.getHeight() - side) / 2, side, side });

        int size = side;
        while (size / 2 >= thumbSize)
        {
            size /= 2;
            image = scaleTo (image, size);
        }
        art.thumb = scaleTo (image, thumbSize);

        if (cacheDir.createDirectory())
        {
            cached.deleteFile();
            juce::FileOutputStream out (cached);
            if (out.openedOk())
                juce::PNGImageFormat().writeImageToStream (art.thumb, out);
        }
    }

    art.blurred = makeBackdrop (art.thumb);

    pickColours (art);
    return art;
}

void ArtCache::pickColours (PackArt& art)
{
    constexpr int hueBuckets = 24;
    struct Sum { double r = 0, g = 0, b = 0, weight = 0; };
    std::array<Sum, hueBuckets> vivid {};
    std::map<int, Sum> common;   // 4-bit-per-channel colour histogram

    const juce::Image::BitmapData data (art.thumb, juce::Image::BitmapData::readOnly);
    for (int y = 0; y < data.height; y += 2)
        for (int x = 0; x < data.width; x += 2)
        {
            const auto c = data.getPixelColour (x, y);
            const float s = c.getSaturation(), v = c.getBrightness();

            auto& q = common[(c.getRed() >> 4) << 8 | (c.getGreen() >> 4) << 4 | (c.getBlue() >> 4)];
            q.r += c.getRed(); q.g += c.getGreen(); q.b += c.getBlue(); q.weight += 1.0;

            if (s > 0.4f && v > 0.35f)
            {
                auto& b = vivid[(size_t) juce::jlimit (0, hueBuckets - 1, (int) (c.getHue() * hueBuckets))];
                const double w = s * s * v;   // favour strongly saturated spots, even small ones
                b.r += c.getRed() * w; b.g += c.getGreen() * w; b.b += c.getBlue() * w; b.weight += w;
            }
        }

    auto average = [] (const Sum& s)
    {
        return juce::Colour ((juce::uint8) (s.r / s.weight), (juce::uint8) (s.g / s.weight), (juce::uint8) (s.b / s.weight));
    };

    const auto best = std::max_element (vivid.begin(), vivid.end(), [] (const Sum& a, const Sum& b) { return a.weight < b.weight; });
    const auto total = (double) (data.width / 2) * (data.height / 2);
    if (best->weight > total * 0.002)
    {
        auto c = average (*best);
        art.accent = juce::Colour::fromHSV (c.getHue(), juce::jlimit (0.55f, 0.85f, c.getSaturation()),
                                            juce::jmax (0.88f, c.getBrightness()), 1.0f);
    }
    else
    {
        // a cover without vivid colours: fall back to a neutral warm tint of its main colour
        art.accent = juce::Colour (0xffd9c7a8);
    }

    const auto mostCommon = std::max_element (common.begin(), common.end(),
                                              [] (const auto& a, const auto& b) { return a.second.weight < b.second.weight; });
    art.base = mostCommon != common.end() ? average (mostCommon->second) : juce::Colours::black;
}

} // namespace ui
