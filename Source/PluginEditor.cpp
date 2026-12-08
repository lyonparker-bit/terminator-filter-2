#include "PluginEditor.h"

namespace
{
    constexpr int S = 5;   // size of one "pixel" in the sprites

    // 16 wide x 12 tall robot head: shades on one side, glowing red eye on the other
    const char* const headSprite[] = {
        "....dddddddd....",
        "...dggggggggd...",
        "..dggwwwwwwggd..",
        "..dgwwwwwwwwgd..",
        "..dkkkkdkrrkgd..",
        "..dkkkkdkrrkgd..",
        "..dgwwwwwwwwgd..",
        "..dgwwwddwwwgd..",
        "..dgwwwwwwwwgd..",
        "...dgwddddwgd...",
        "...dgwdwdwdgd...",
        "....dddddddd...."
    };

    // leather jacket
    const char* const bodySprite[] = {
        "..dddddddddddd..",
        ".dkkkkkkkkkkkkd.",
        "dkkkkkkddkkkkkkd",
        "dkkkkkkddkkkkkkd",
        "dkkkkkkddkkkkkkd",
        "dkkkkkkddkkkkkkd"
    };

    // big shotgun
    const char* const gunSprite[] = {
        "dddddddddddddd",
        "dggggggggggggg",
        "..dwwdd.......",
        "..ddd........."
    };

    juce::Colour pal (char c)
    {
        switch (c)
        {
            case 'd': return juce::Colour (0xff2b2d33);
            case 'g': return juce::Colour (0xff8a909c);
            case 'w': return juce::Colour (0xffd5dae3);
            case 'k': return juce::Colour (0xff050506);
            case 'r': return juce::Colour (0xffff2a2a);
            default:  return juce::Colours::transparentBlack;
        }
    }

    template <size_t N>
    void drawSprite (juce::Graphics& g, const char* const (&rows)[N], int x, int y)
    {
        for (size_t r = 0; r < N; ++r)
            for (int c = 0; rows[r][c] != 0; ++c)
                if (rows[r][c] != '.')
                {
                    g.setColour (pal (rows[r][c]));
                    g.fillRect (x + c * S, y + (int) r * S, S, S);
                }
    }

    struct Pos { int groundY, hx, hy, gx, gy; };

    Pos computePos (juce::Rectangle<int> sc)
    {
        Pos p;
        p.groundY = sc.getBottom() - 24;
        p.hx = sc.getX() + 24;
        p.hy = p.groundY - 18 * S;
        p.gx = p.hx + 8 * S;
        p.gy = p.hy + 12 * S + S;
        return p;
    }

    juce::Colour typeColour (int t)
    {
        return t == 0 ? juce::Colour (0xffff4a2a)    // low-pass: orange-red
             : t == 1 ? juce::Colour (0xffffd34a)    // band-pass: yellow
                      : juce::Colour (0xff4ad8ff);   // high-pass: cyan
    }

    const juce::Colour knobColours[8] = {
        juce::Colour (0xffff4a2a), juce::Colour (0xffff3dd0), juce::Colour (0xffffffff), juce::Colour (0xff7dff4a),
        juce::Colour (0xffffd34a), juce::Colour (0xff4ad8ff), juce::Colour (0xffb06bff), juce::Colour (0xff4affc0)
    };

    const char* const quips[] = { "I'LL BE BACK", "HASTA LA VISTA, BABY", "GET TO THE FILTER!" };
    float snap4 (float v) { return std::floor (v / 4.0f) * 4.0f; }
}

//==============================================================================
TerminatorFilterAudioProcessorEditor::TerminatorFilterAudioProcessorEditor (TerminatorFilterAudioProcessor& p)
    : AudioProcessorEditor (&p), proc (p)
{
    static const char* ids[]   = { "cutoff", "res", "drive", "fx", "morph", "rate", "depth", "width" };
    static const char* names[] = { "Cutoff", "Reso", "Drive", "FX Mix", "Phaser <> Flanger", "Rate", "Depth", "Width" };

    const auto red = juce::Colour (0xffe0242b);

    for (size_t i = 0; i < knobs.size(); ++i)
    {
        auto& k = knobs[i];
        k.slider.setColour (juce::Slider::rotarySliderFillColourId, red);
        k.slider.setColour (juce::Slider::thumbColourId, juce::Colours::white);
        k.slider.setColour (juce::Slider::textBoxTextColourId, juce::Colours::white);
        k.slider.setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
        addAndMakeVisible (k.slider);

        k.label.setText (names[i], juce::dontSendNotification);
        k.label.setJustificationType (juce::Justification::centred);
        k.label.setColour (juce::Label::textColourId, juce::Colours::lightgrey);
        addAndMakeVisible (k.label);

        k.attachment = std::make_unique<SliderAttachment> (proc.apvts, ids[i], k.slider);
        k.slider.addListener (this);   // turning any knob fires a bullet
    }

    for (int i = 0; i < proc.getNumPrograms(); ++i)
        presetBox.addItem (proc.getProgramName (i), i + 1);
    presetBox.setSelectedItemIndex (proc.getCurrentProgram(), juce::dontSendNotification);
    presetBox.onChange = [this] { proc.setCurrentProgram (presetBox.getSelectedItemIndex()); };
    addAndMakeVisible (presetBox);

    typeBox.addItemList ({ "Low-pass", "Band-pass", "High-pass" }, 1);
    addAndMakeVisible (typeBox);
    typeAttachment = std::make_unique<ComboAttachment> (proc.apvts, "type", typeBox);

    setSize (640, 560);
    startTimerHz (60);
}

TerminatorFilterAudioProcessorEditor::~TerminatorFilterAudioProcessorEditor()
{
    stopTimer();
    for (auto& k : knobs) k.slider.removeListener (this);
}

//==============================================================================
void TerminatorFilterAudioProcessorEditor::resized()
{
    auto area = getLocalBounds().reduced (20);
    auto top  = area.removeFromTop (44);
    top.removeFromLeft (300);
    typeBox.setBounds (top.removeFromRight (110).reduced (0, 8));
    top.removeFromRight (10);
    presetBox.setBounds (top.reduced (0, 8));

    area.removeFromTop (6);
    sceneArea = area.removeFromTop (230);
    area.removeFromTop (10);

    const int cols = 4, rows = 2;
    const int cw = area.getWidth() / cols, rh = area.getHeight() / rows;
    for (size_t i = 0; i < knobs.size(); ++i)
    {
        auto cell = juce::Rectangle<int> (area.getX() + (int) (i % cols) * cw,
                                          area.getY() + (int) (i / cols) * rh, cw, rh).reduced (6);
        knobs[i].label.setBounds (cell.removeFromTop (20));
        knobs[i].slider.setBounds (cell);
    }
}

//==============================================================================
void TerminatorFilterAudioProcessorEditor::spawnBullet (float yOffset, juce::Colour c, float size, float vxScale)
{
    const auto pos = computePos (sceneArea);
    Bullet b;
    b.x   = (float) (pos.gx + 14 * S);
    b.y0  = b.y = (float) (pos.gy + 2 * S) + yOffset;
    b.age = 0.0f;
    b.vx  = (240.0f + param ("rate") * 40.0f) * vxScale;
    b.size = size;
    b.col  = c;
    bullets.push_back (b);
}

void TerminatorFilterAudioProcessorEditor::spawnSparks (float x, float y, juce::Colour c)
{
    const int n = 5 + (int) (param ("drive") * 10.0f);
    for (int i = 0; i < n; ++i)
        sparks.push_back ({ x, y, -20.0f - rng.nextFloat() * 120.0f,
                            (rng.nextFloat() - 0.5f) * 160.0f, 0.5f, c });
}

void TerminatorFilterAudioProcessorEditor::fireVolley()
{
    ++volleyCount;
    const float fx = param ("fx"), width = param ("width"), res = param ("res"), drive = param ("drive");
    const auto col = typeColour ((int) param ("type"));
    const int n = 1 + (int) (fx * 3.0f + 0.5f);   // more FX mix = bigger volley

    for (int i = 0; i < n; ++i)
    {
        const float lane = (((i + volleyCount) % 2) == 0) ? -1.0f : 1.0f;   // alternate "left" / "right" lanes
        spawnBullet (lane * width * 45.0f + (float) (i / 2) * 5.0f, col, 6.0f + res * 8.0f, 1.0f - 0.08f * (float) i);
    }

    flash = 1.0f;
    shake += 1.0f + drive * 5.0f;

    if (volleyCount % 8 == 0)
    {
        quipIndex = (quipIndex + 1) % 3;
        quipFrames = 110;
    }
}

void TerminatorFilterAudioProcessorEditor::sliderValueChanged (juce::Slider* s)
{
    const auto now = juce::Time::getMillisecondCounter();
    if (now - lastKnobShot < 90) return;
    lastKnobShot = now;

    for (size_t i = 0; i < knobs.size(); ++i)
        if (&knobs[i].slider == s)
        {
            spawnBullet ((rng.nextFloat() - 0.5f) * 30.0f, knobColours[i], 7.0f, 1.25f);
            flash = 1.0f;
            shake += 1.5f;
        }
}

//==============================================================================
void TerminatorFilterAudioProcessorEditor::timerCallback()
{
    const float dt = 1.0f / 60.0f;

    // Follow the real LFO from the audio thread; free-run if no audio is flowing so it still animates
    const float raw = proc.uiPhase.load();
    idleFrames = (raw == lastRaw) ? idleFrames + 1 : 0;
    lastRaw = raw;

    float ph;
    if (idleFrames > 20)
    {
        localPhase += param ("rate") / 60.0f;
        if (localPhase >= 1.0f) localPhase -= 1.0f;
        ph = localPhase;
    }
    else
    {
        ph = raw;
        localPhase = raw;
    }

    if (ph < lastPhase - 0.5f) fireVolley();   // LFO wrapped = new volley
    lastPhase = ph;
    phaseNow  = ph;

    const float depth = param ("depth");

    for (size_t i = bullets.size(); i-- > 0;)
    {
        auto& b = bullets[i];
        b.age += dt;
        b.x   += b.vx * dt;
        b.y    = b.y0 + std::sin (b.age * 14.0f) * depth * 14.0f;   // depth = wobble

        if (b.x >= (float) hitX())
        {
            spawnSparks ((float) hitX(), b.y, b.col);
            hitFlash = 1.0f;
            bullets.erase (bullets.begin() + (long) i);
        }
    }

    for (size_t i = sparks.size(); i-- > 0;)
    {
        auto& p = sparks[i];
        p.x += p.vx * dt;  p.y += p.vy * dt;  p.vy += 200.0f * dt;  p.life -= dt;
        if (p.life <= 0.0f) sparks.erase (sparks.begin() + (long) i);
    }

    flash *= 0.85f;  shake *= 0.85f;  hitFlash *= 0.9f;
    if (quipFrames > 0) --quipFrames;
    ++frame;

    repaint (sceneArea);
}

//==============================================================================
void TerminatorFilterAudioProcessorEditor::paint (juce::Graphics& g)
{
    g.fillAll (juce::Colour (0xff0b0b0d));

    const auto red = juce::Colour (0xffe0242b);
    g.setColour (red);
    g.setFont (juce::FontOptions (28.0f, juce::Font::bold));
    g.drawText ("TERMINATOR FILTER", getLocalBounds().removeFromTop (64).reduced (20, 0),
                juce::Justification::centredLeft);

    const auto sc  = sceneArea;
    const auto pos = computePos (sc);
    const float cutoff = param ("cutoff"), morph = param ("morph"), depth = param ("depth");
    const float cutNorm = juce::jlimit (0.0f, 1.0f, std::log (cutoff / 20.0f) / std::log (1000.0f));
    const float pulse   = 0.5f + 0.5f * std::sin (phaseNow * juce::MathConstants<float>::twoPi);

    g.saveState();
    g.reduceClipRegion (sc);

    // background, grid, stars
    g.setColour (juce::Colour (0xff140709));
    g.fillRect (sc);
    g.setColour (juce::Colour (0x18ff2a2a));
    for (int x = sc.getX(); x < sc.getRight(); x += 20) g.fillRect (x, sc.getY(), 1, sc.getHeight());
    for (int y = sc.getY(); y < sc.getBottom(); y += 20) g.fillRect (sc.getX(), y, sc.getWidth(), 1);
    for (int i = 0; i < 28; ++i)
        if (((frame / 12) + i) % 4 != 0)
        {
            g.setColour (juce::Colours::white.withAlpha (0.35f));
            g.fillRect (sc.getX() + (i * 97) % sc.getWidth(), sc.getY() + 6 + (i * 53) % (sc.getHeight() - 70), 2, 2);
        }

    // screen shake (driven by Drive + each shot)
    g.addTransform (juce::AffineTransform::translation ((rng.nextFloat() - 0.5f) * shake,
                                                        (rng.nextFloat() - 0.5f) * shake));

    // ground
    g.setColour (juce::Colour (0xff2a0d10));
    g.fillRect (sc.getX() - 10, pos.groundY, sc.getWidth() + 20, 40);
    g.setColour (red);
    g.fillRect (sc.getX() - 10, pos.groundY, sc.getWidth() + 20, 3);

    // SKYNET server box (the target)
    {
        const int bx = hitX(), by = pos.groundY - 84, bw = 52, bh = 84;
        g.setColour (juce::Colour (0xff1c1f26).interpolatedWith (red, hitFlash * 0.7f));
        g.fillRect (bx, by, bw, bh);
        g.setColour (juce::Colour (0xff8a909c));
        g.drawRect (bx, by, bw, bh, 2);
        for (int i = 0; i < 4; ++i)
        {
            const bool on = ((frame / 15) + i) % 3 != 0;
            g.setColour (on ? juce::Colour (0xff7dff4a) : juce::Colour (0xff1d3a14));
            g.fillRect (bx + 8, by + 22 + i * 12, 6, 6);
        }
        g.setColour (juce::Colours::white);
        g.setFont (juce::FontOptions ("Courier New", 10.0f, juce::Font::bold));
        g.drawText ("SKYNET", bx, by + 4, bw, 14, juce::Justification::centred);
    }

    // the Terminator
    drawSprite (g, bodySprite, pos.hx, pos.hy + 12 * S);
    drawSprite (g, headSprite, pos.hx, pos.hy);
    drawSprite (g, gunSprite,  pos.gx, pos.gy);

    // eye glow: brighter with cutoff, pulses with the LFO and the audio level
    {
        const float cx = (float) (pos.hx + 10 * S), cy = (float) (pos.hy + 5 * S);
        const float r  = 16.0f + 26.0f * cutNorm + 10.0f * pulse + proc.uiLevel.load() * 20.0f;
        juce::ColourGradient grad (juce::Colour (0xffff2a2a).withAlpha (0.25f + 0.5f * cutNorm), cx, cy,
                                   juce::Colour (0xffff2a2a).withAlpha (0.0f), cx + r, cy, true);
        g.setGradientFill (grad);
        g.fillEllipse (cx - r, cy - r, r * 2.0f, r * 2.0f);
        g.setColour (juce::Colour (0xffff6a6a));
        g.fillRect (pos.hx + 9 * S, pos.hy + 4 * S, 2 * S, 2 * S);
    }

    // muzzle flash
    if (flash > 0.05f)
    {
        const float mx = (float) (pos.gx + 14 * S), my = (float) (pos.gy + 2 * S), sz = flash * 26.0f;
        g.setColour (juce::Colour (0xffffd34a));
        g.fillRect (snap4 (mx), snap4 (my - sz * 0.5f), snap4 (sz) + 4.0f, snap4 (sz) + 4.0f);
        g.fillRect (snap4 (mx), snap4 (my - 2.0f), snap4 (sz * 2.0f) + 4.0f, 4.0f);
        g.setColour (juce::Colours::white);
        g.fillRect (snap4 (mx) + 2.0f, snap4 (my - sz * 0.25f), snap4 (sz * 0.5f) + 4.0f, snap4 (sz * 0.5f) + 4.0f);
    }

    // bullets: phaser = expanding rings, flanger = echo ghosts, both blend with the knob
    const int ghosts = (int) std::round (morph * 3.0f);
    for (const auto& b : bullets)
    {
        const float sz = b.size * (1.0f + 0.35f * std::sin (b.age * 20.0f));   // swell
        const float x = b.x, y = b.y;

        for (int gi = ghosts; gi >= 1; --gi)
        {
            const float gx = x - (float) gi * (8.0f + (1.0f - cutNorm) * 14.0f);
            g.setColour (b.col.withAlpha (0.5f / (float) gi));
            g.fillRect (snap4 (gx - sz * 0.5f), snap4 (y - sz * 0.5f), snap4 (sz) + 4.0f, snap4 (sz) + 4.0f);
        }

        if (morph < 0.75f)
        {
            const float rr = sz * (1.2f + b.age * 3.0f * (1.0f - morph));
            g.setColour (b.col.withAlpha (0.7f * (1.0f - morph)));
            g.drawRect (snap4 (x - rr), snap4 (y - rr), snap4 (rr * 2.0f), snap4 (rr * 2.0f), 2.0f);
        }

        g.setColour (b.col);
        g.fillRect (snap4 (x - sz * 0.5f), snap4 (y - sz * 0.5f), snap4 (sz) + 4.0f, snap4 (sz) + 4.0f);
        g.setColour (juce::Colours::white.withAlpha (0.8f));
        g.fillRect (snap4 (x - sz * 0.25f), snap4 (y - sz * 0.25f), 4.0f, 4.0f);
    }

    for (const auto& p : sparks)
    {
        g.setColour (p.col.withAlpha (juce::jlimit (0.0f, 1.0f, p.life * 2.0f)));
        g.fillRect (snap4 (p.x), snap4 (p.y), 4.0f, 4.0f);
    }

    // speech bubble
    if (quipFrames > 0 && quipIndex >= 0)
    {
        const juce::String q = quips[quipIndex];
        const int w = q.length() * 9 + 18, bx = pos.hx + 90, by = sc.getY() + 12;
        juce::Path tail;
        tail.addTriangle ((float) (bx + 8), (float) (by + 26), (float) (bx + 24), (float) (by + 26),
                          (float) (pos.hx + 50), (float) (pos.hy - 6));
        g.setColour (juce::Colours::white);
        g.fillRect (bx, by, w, 26);
        g.fillPath (tail);
        g.setColour (juce::Colours::black);
        g.drawRect (bx, by, w, 26, 2);
        g.setFont (juce::FontOptions ("Courier New", 13.0f, juce::Font::bold));
        g.drawText (q, bx, by, w, 26, juce::Justification::centred);
    }

    // mode readout in the ground strip
    g.setColour (juce::Colour (0xff8a3a3d));
    g.setFont (juce::FontOptions ("Courier New", 11.0f, juce::Font::bold));
    g.drawText (juce::String ("AMMO: ") + (morph < 0.34f ? "PHASER RINGS" : morph > 0.66f ? "FLANGER ECHO" : "HYBRID")
                    + "   WOBBLE: " + juce::String ((int) (depth * 100.0f)) + "%",
                sc.getX() + 10, pos.groundY + 6, sc.getWidth() - 20, 16, juce::Justification::centredLeft);

    g.restoreState();

    g.setColour (juce::Colour (0xff3a0f11));
    g.drawRect (sc, 2);
}
