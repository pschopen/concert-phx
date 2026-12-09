// Concert-PHX - open source algorithmic reverb
// Copyright (C) 2026 pschopen, GPL-3.0-or-later

#include "Displays.h"

#include "GlobalPrefs.h"
#include "PluginProcessor.h"
#include "dsp/Eq.h"

namespace ui
{

MeterArea::MeterArea (ConcertPHXProcessor& p) : proc (p)
{
    addAndMakeVisible (threshold);
    threshold.setTooltip ("Silence threshold: below this level Concert-PHX pauses processing to save CPU. "
                          "Lower it if very quiet tails are cut off");
    threshold.onClick = [this]
    {
        juce::PopupMenu m;
        m.addSectionHeader ("Silence threshold");
        const float cur = GlobalPrefs::get().thresholdDb();
        for (int db = -48; db >= -144; db -= 6)
            m.addItem (db, juce::String (db) + " dB" + (db == -108 ? "  (default)" : ""), true, std::abs (cur - (float) db) < 0.5f);
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&threshold), [] (int r)
                         {
                             if (r != 0)
                                 GlobalPrefs::get().set ("thresholdDb", r);
                         });
    };
    setTooltip ("EQ of the reverb signal. Square point: cut filter - drag for its frequency, mouse wheel or right-click "
                "for its type (also the four buttons below). Points 1-5: drag left/right for frequency, up/down for gain; "
                "mouse wheel: width; double-click: reset. Presets store the whole EQ. For a darker room, try Damping "
                "on the Tail page first. Click elsewhere to switch the live spectrum on or off.");
    addAndMakeVisible (eqButton);
    eqButton.setClickingTogglesState (true);
    eqButton.getProperties().set ("pill", true);
    eqButton.setTooltip ("Switch the whole EQ on or off, cut filter included. Off lets you hear the reverb without "
                         "any EQ; loading a preset switches it back on");
    eqAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (proc.apvts, ConcertPHXProcessor::kEqOnId, eqButton);
    startTimerHz (30);
}

juce::Rectangle<float> MeterArea::plotArea() const
{
    auto r = getLocalBounds().toFloat();
    r.removeFromBottom (18.0f); // frequency labels, inside the same field
    return r;
}

// ---------------------------------------------------------------------------
LevelMeters::LevelMeters (ConcertPHXProcessor& p) : proc (p)
{
    setTooltip ("Input and output level (left / right)");
    startTimerHz (30);
}

void LevelMeters::timerCallback()
{
    const float in[2] = { proc.inPeak[0].exchange (0.0f), proc.inPeak[1].exchange (0.0f) };
    const float out[2] = { proc.outPeak[0].exchange (0.0f), proc.outPeak[1].exchange (0.0f) };
    const float v[4] = { in[0], in[1], out[0], out[1] };
    for (int i = 0; i < 4; ++i)
    {
        const float db = juce::Decibels::gainToDecibels (v[i], -60.0f);
        meters[i] = std::max (db, meters[i] - 1.5f);
        if (db >= peaks[i]) { peaks[i] = db; peakHold[i] = 45; }
        else if (--peakHold[i] < 0) peaks[i] = std::max (-60.0f, peaks[i] - 0.8f);
    }
    repaint();
}

void LevelMeters::paint (juce::Graphics& g)
{
    auto b = getLocalBounds().toFloat();
    auto labels = b.removeFromBottom (14.0f);
    b.removeFromBottom (6.0f);
    const float bw = 7.0f, gap = 4.0f, pairGap = 12.0f;
    const float total = 4.0f * bw + 2.0f * gap + pairGap;
    const float x0 = b.getCentreX() - total * 0.5f;
    for (int i = 0; i < 4; ++i)
    {
        const float x = x0 + (float) i * (bw + gap) + (i >= 2 ? pairGap - gap : 0.0f);
        auto bar = juce::Rectangle<float> (x, b.getY(), bw, b.getHeight());
        g.setColour (col::track);
        g.fillRoundedRectangle (bar, bw * 0.5f);
        const float frac = juce::jlimit (0.0f, 1.0f, (meters[i] + 60.0f) / 60.0f);
        if (frac > 0.01f)
        {
            auto lit = bar.withTop (bar.getBottom() - juce::jmax (bw, frac * bar.getHeight()));
            g.setColour (meters[i] > -0.5f ? col::danger : col::accent);
            g.fillRoundedRectangle (lit, bw * 0.5f);
        }
        const float py = bar.getBottom() - juce::jlimit (0.0f, 1.0f, (peaks[i] + 60.0f) / 60.0f) * (bar.getHeight() - 2.0f) - 2.0f;
        if (peaks[i] > -59.0f)
        {
            g.setColour (col::text.withAlpha (0.7f));
            g.fillRoundedRectangle (bar.getX() + 1.0f, py, bw - 2.0f, 2.0f, 1.0f);
        }
    }
    g.setColour (col::textFaint);
    g.setFont (capsFont (7.5f));
    g.drawText ("IN", juce::Rectangle<float> (x0 - 6.0f, labels.getY(), 2.0f * bw + gap + 12.0f, labels.getHeight()), juce::Justification::centred);
    g.drawText ("OUT", juce::Rectangle<float> (x0 + 2.0f * bw + gap + pairGap - 6.0f, labels.getY(), 2.0f * bw + gap + 12.0f, labels.getHeight()), juce::Justification::centred);
}

float MeterArea::xForFreq (float f, juce::Rectangle<float> r) const
{
    const float t = std::log10 (f / 20.0f) / 3.0f;
    return r.getX() + t * r.getWidth();
}

void MeterArea::resized()
{
    auto p = plotArea();
    threshold.setBounds ((int) p.getRight() - 88, (int) p.getY() + 8, 20, 20); // next to the EQ switch
    eqButton.setBounds ((int) p.getRight() - 60, (int) p.getY() + 8, 52, 20);
}

// ---------------------------------------------------------------------------
juce::RangedAudioParameter* MeterArea::eqParam (int band, const char* what) const
{
    return proc.apvts.getParameter (ConcertPHXProcessor::eqId (band, what));
}

float MeterArea::eqValue (int band, const char* what) const
{
    return proc.apvts.getRawParameterValue (ConcertPHXProcessor::eqId (band, what))->load();
}

void MeterArea::setEqValue (int band, const char* what, float v)
{
    if (auto* p = eqParam (band, what))
        p->setValueNotifyingHost (p->convertTo0to1 (p->getNormalisableRange().snapToLegalValue (v)));
}

bool MeterArea::eqEnabled() const { return proc.apvts.getRawParameterValue (ConcertPHXProcessor::kEqOnId)->load() > 0.5f; }

void MeterArea::switchEqOn()
{
    // editing a point while the EQ is off: switch it on, so the change is audible
    if (! eqEnabled())
        if (auto* on = proc.apvts.getParameter (ConcertPHXProcessor::kEqOnId))
        {
            on->beginChangeGesture();
            on->setValueNotifyingHost (1.0f);
            on->endChangeGesture();
        }
}

float MeterArea::yForGain (float db, juce::Rectangle<float> r) const
{
    // EQ scale: 0 dB in the middle, +-18 dB at the edges
    return r.getCentreY() - db / 18.0f * (r.getHeight() * 0.5f - 4.0f);
}

float MeterArea::gainForY (float y, juce::Rectangle<float> r) const
{
    return (r.getCentreY() - y) / (r.getHeight() * 0.5f - 4.0f) * 18.0f;
}

float MeterArea::freqForX (float x, juce::Rectangle<float> r) const
{
    return 20.0f * std::pow (1000.0f, juce::jlimit (0.0f, 1.0f, (x - r.getX()) / r.getWidth()));
}

juce::RangedAudioParameter* MeterArea::outFreqParam() const { return proc.apvts.getParameter ("outFreq"); }

double MeterArea::eqTotalDb (double freq) const
{
    if (! eqEnabled())
        return 0.0;
    double db = 0.0;
    for (int b = 0; b < fx::kEqBands; ++b)
        db += fx::eqMagnitudeDb (fx::eqCoeffs (fx::eqBandType (b), { eqValue (b, "Freq"), eqValue (b, "Gain"), eqValue (b, "Q") }, 48000.0), freq, 48000.0);
    return db;
}

juce::Point<float> MeterArea::nodePosition (int band, juce::Rectangle<float> r) const
{
    if (band == kFilterNode)
    {
        // on the curve at the corner frequency
        const double fc = fx::stepValue (fx::kOutFreq, proc.apvts.getRawParameterValue ("outFreq")->load());
        const double db = eqEnabled() ? filterMagDb (fc) + eqTotalDb (fc) : 0.0;
        return { xForFreq ((float) fc, r), juce::jlimit (r.getY() + 6.0f, r.getBottom() - 6.0f, yForGain ((float) db, r)) };
    }
    return { xForFreq (eqValue (band, "Freq"), r), yForGain (eqValue (band, "Gain"), r) };
}

int MeterArea::bandAt (juce::Point<float> p) const
{
    const auto r = plotArea();
    int best = -1;
    float bestD = 11.0f;
    for (int b = 0; b <= kFilterNode; ++b)
    {
        const float d = nodePosition (b, r).getDistanceFrom (p);
        if (d < bestD) { bestD = d; best = b; }
    }
    return best;
}

float MeterArea::filterMagDb (double f) const
{
    auto& s = proc.apvts;
    const float typeN = s.getRawParameterValue ("filterType")->load();
    const float freqN = s.getRawParameterValue ("outFreq")->load();
    const int type = fx::stepIndex (fx::kFilterType, typeN);
    const double fc = fx::stepValue (fx::kOutFreq, freqN);
    const double sr = 48000.0;
    const double w = 2.0 * juce::MathConstants<double>::pi * f / sr;
    const std::complex<double> z1 = std::polar (1.0, -w), z2 = z1 * z1;
    std::complex<double> h;
    if (type == 0 || type == 2)
    {
        const double k = std::tan (juce::MathConstants<double>::pi * std::min (fc, sr * 0.49) / sr);
        const double a1 = (k - 1) / (k + 1);
        if (type == 0) h = (k / (1 + k)) * (1.0 + z1) / (1.0 + a1 * z1);
        else h = (1 / (1 + k)) * (1.0 - z1) / (1.0 + a1 * z1);
    }
    else
    {
        const double ww = 2.0 * juce::MathConstants<double>::pi * std::min (fc, sr * 0.49) / sr;
        const double c = std::cos (ww), sn = std::sin (ww), al = sn / (2 * 0.7071067811865476), a0 = 1 + al;
        double b0, b1, b2;
        if (type == 1) { b0 = (1 - c) / 2; b1 = 1 - c; b2 = b0; }
        else { b0 = (1 + c) / 2; b1 = -(1 + c); b2 = b0; }
        h = (b0 + b1 * z1 + b2 * z2) / (a0 - 2 * c * z1 + (1 - al) * z2);
    }
    return (float) (20.0 * std::log10 (std::max (std::abs (h), 1e-9)));
}

void MeterArea::timerCallback()
{
    if (! isShowing())
        return; // on a hidden page
    if (proc.spectrumOn)
    {
        int s1, z1, s2, z2;
        const int avail = proc.specFifo.getNumReady();
        proc.specFifo.prepareToRead (avail, s1, z1, s2, z2);
        auto push = [this] (const float* d, int n) { for (int i = 0; i < n; ++i) { ring[(size_t) ringPos] = d[i]; ringPos = (ringPos + 1) & 2047; } };
        push (proc.specBuffer.data() + s1, z1);
        push (proc.specBuffer.data() + s2, z2);
        proc.specFifo.finishedRead (z1 + z2);
        for (int i = 0; i < 2048; ++i)
        {
            const float win = 0.5f - 0.5f * std::cos (juce::MathConstants<float>::twoPi * (float) i / 2047.0f);
            fftData[(size_t) i] = ring[(size_t) ((ringPos + i) & 2047)] * win;
        }
        std::fill (fftData.begin() + 2048, fftData.end(), 0.0f);
        fft.performFrequencyOnlyForwardTransform (fftData.data());
        for (int i = 0; i < 1024; ++i)
        {
            const float db = juce::Decibels::gainToDecibels (fftData[(size_t) i] / 512.0f, -120.0f);
            spectrum[(size_t) i] = db > spectrum[(size_t) i] ? 0.6f * db + 0.4f * spectrum[(size_t) i] : spectrum[(size_t) i] - 1.2f;
        }
    }
    repaint();
}

void MeterArea::paint (juce::Graphics& g)
{
    // one dark field: plot with the frequency labels under it
    g.setColour (col::glass);
    g.fillRoundedRectangle (getLocalBounds().toFloat(), 10.0f);
    auto plot = plotArea();

    // grid
    // one scale for the response of the reverb signal (output filter + EQ): 0 dB in the middle
    g.setFont (font (9.5f));
    for (int db : { 12, 6, -6, -12 })
    {
        const float y = yForGain ((float) db, plot);
        g.setColour (col::accent.withAlpha (std::abs (db) == 12 ? 0.1f : 0.05f));
        g.drawHorizontalLine ((int) y, plot.getX(), plot.getRight());
        if (std::abs (db) == 12)
        {
            g.setColour (col::textDim.withAlpha (0.8f));
            g.drawText ((db > 0 ? "+" : "") + juce::String (db), juce::Rectangle<float> (plot.getX() + 3.0f, y - 7.0f, 24.0f, 14.0f), juce::Justification::centredLeft);
        }
    }
    {
        const float y0 = yForGain (0.0f, plot);
        g.setColour (col::accent.withAlpha (0.22f));
        const float dash[] = { 3.0f, 3.0f };
        g.drawDashedLine ({ plot.getX(), y0, plot.getRight(), y0 }, dash, 2, 1.0f);
        g.setColour (col::textDim.withAlpha (0.8f));
        g.drawText ("0 dB", juce::Rectangle<float> (plot.getX() + 3.0f, y0 - 13.0f, 30.0f, 12.0f), juce::Justification::centredLeft);
    }
    for (float f : { 20.0f, 200.0f, 2000.0f, 20000.0f })
    {
        const float x = xForFreq (f, plot);
        g.setColour (col::accent.withAlpha (0.09f));
        g.drawVerticalLine ((int) x, plot.getY(), plot.getBottom());
        g.setColour (col::textDim);
        const juce::String lab = f >= 1000.0f ? juce::String ((int) (f / 1000.0f)) + "K" : juce::String ((int) f);
        g.drawText (lab, juce::Rectangle<float> (juce::jlimit (plot.getX(), plot.getRight() - 30.0f, x - 15.0f), plot.getBottom() + 1.0f, 30.0f, 14.0f), juce::Justification::centred);
    }

    // spectrum
    if (proc.spectrumOn)
    {
        juce::Path sp;
        sp.startNewSubPath (plot.getX(), plot.getBottom());
        for (int px = 0; px <= (int) plot.getWidth(); px += 2)
        {
            const float f = 20.0f * std::pow (1000.0f, (float) px / plot.getWidth());
            const int bin = juce::jlimit (1, 1023, (int) (f / 48000.0f * 2048.0f));
            const float db = spectrum[(size_t) bin] + 6.0f;
            const float y = juce::jlimit (plot.getY(), plot.getBottom(), plot.getY() + plot.getHeight() * (-db / 60.0f));
            sp.lineTo (plot.getX() + (float) px, y);
        }
        sp.lineTo (plot.getRight(), plot.getBottom());
        sp.closeSubPath();
        juce::ColourGradient sg (col::accent.withAlpha (0.3f), 0, plot.getY(), col::accent.withAlpha (0.02f), 0, plot.getBottom(), false);
        g.setGradientFill (sg);
        g.fillPath (sp);
    }
    else
    {
        g.setColour (col::textDim.withAlpha (0.35f));
        g.setFont (font (11.0f));
        g.drawText ("click to show spectrum", plot.reduced (8.0f), juce::Justification::centredBottom);
    }

    // response of the reverb signal: output filter (buttons + Out Freq) and the 5-band EQ in series
    {
        const bool on = eqEnabled();
        fx::EqCoeffs k[fx::kEqBands];
        for (int b = 0; b < fx::kEqBands; ++b)
            k[b] = fx::eqCoeffs (fx::eqBandType (b), { eqValue (b, "Freq"), eqValue (b, "Gain"), eqValue (b, "Q") }, 48000.0);
        const float y0 = yForGain (0.0f, plot);
        juce::Path total, fill, eqOnly;
        fill.startNewSubPath (plot.getX(), y0);
        for (int px = 0; px <= (int) plot.getWidth(); ++px)
        {
            const double f = 20.0 * std::pow (1000.0, (double) px / plot.getWidth());
            double eqDb = 0.0;
            if (on)
                for (auto& c : k)
                    eqDb += fx::eqMagnitudeDb (c, f, 48000.0);
            const double db = eqDb + (on ? filterMagDb (f) : 0.0);
            const float x = plot.getX() + (float) px;
            // past the scale the curve leaves the plot (clipped below) instead of running flat along its edge
            const float y = juce::jlimit (plot.getY() - 40.0f, plot.getBottom() + 40.0f, yForGain ((float) db, plot));
            const float ye = juce::jlimit (plot.getY() - 40.0f, plot.getBottom() + 40.0f, yForGain ((float) eqDb, plot));
            if (px == 0) { total.startNewSubPath (x, y); eqOnly.startNewSubPath (x, ye); }
            else { total.lineTo (x, y); eqOnly.lineTo (x, ye); }
            fill.lineTo (x, y);
        }
        fill.lineTo (plot.getRight(), y0);
        fill.closeSubPath();
        g.saveState(); // the curves are clipped to the plot, the points and readout are not
        g.reduceClipRegion (plot.toNearestInt());
        g.setColour (col::accent.withAlpha (0.13f));
        g.fillPath (fill);
        if (on)
        {
            // the EQ alone, faint, so you see what the filter adds on top
            const float dash[] = { 2.0f, 3.0f };
            juce::Path dashed;
            juce::PathStrokeType (1.0f).createDashedStroke (dashed, eqOnly, dash, 2);
            g.setColour (col::accent2.withAlpha (0.35f));
            g.fillPath (dashed);
        }
        if (on)
        {
            g.setColour (col::accent.withAlpha (0.25f));
            g.strokePath (total, juce::PathStrokeType (5.0f));
        }
        g.setColour (on ? col::accent : col::textDim.withAlpha (0.6f)); // grey line: EQ switched off
        g.strokePath (total, juce::PathStrokeType (on ? 2.0f : 1.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.restoreState();

        // output filter point (square, labelled with its type)
        {
            const int ft = fx::stepIndex (fx::kFilterType, proc.apvts.getRawParameterValue ("filterType")->load());
            static const char* ftName[] = { "LP 6", "LP 12", "HP 6", "HP 12" };
            const auto p = nodePosition (kFilterNode, plot);
            const bool hot = hoverBand == kFilterNode || dragBand == kFilterNode;
            auto r = juce::Rectangle<float> (12.0f, 12.0f).withCentre (p);
            g.setColour ((on ? col::accent : col::textDim).withAlpha (hot ? 0.3f : 0.14f));
            g.fillRoundedRectangle (r.expanded (hot ? 6.0f : 4.0f), 5.0f);
            g.setColour (on ? (hot ? col::accent2 : col::accent) : col::textDim);
            g.fillRoundedRectangle (r, 3.0f);
            g.setFont (font (8.5f, true));
            g.setColour (on ? col::lcd.withAlpha (0.85f) : col::textDim);
            const bool lp = ft < 2;
            g.drawText (ftName[juce::jlimit (0, 3, ft)], juce::Rectangle<float> (lp ? p.x - 46.0f : p.x + 9.0f, p.y + 7.0f, 38.0f, 12.0f),
                        lp ? juce::Justification::centredRight : juce::Justification::centredLeft);
        }

        // EQ points: filled dots with a soft halo, the number inside
        for (int b = 0; b < fx::kEqBands; ++b)
        {
            const auto p = nodePosition (b, plot);
            const bool hot = b == hoverBand || b == dragBand;
            auto r = juce::Rectangle<float> (14.0f, 14.0f).withCentre (p);
            g.setColour ((on ? col::accent : col::textDim).withAlpha (hot ? 0.3f : 0.14f));
            g.fillEllipse (r.expanded (hot ? 6.0f : 4.0f));
            g.setColour (on ? (hot ? col::accent2 : col::accent) : col::textDim);
            g.fillEllipse (r);
            g.setColour (col::glass);
            g.setFont (font (8.5f, true));
            g.drawText (juce::String (b + 1), r, juce::Justification::centred);
        }

        // readout of the point under the mouse
        const int shown = dragBand >= 0 ? dragBand : hoverBand;
        auto hz = [] (double v) { return v >= 1000.0 ? juce::String (v / 1000.0, v >= 10000.0 ? 1 : 2) + " kHz" : juce::String (juce::roundToInt (v)) + " Hz"; };
        juce::String txt;
        if (shown == kFilterNode)
        {
            const int ft = fx::stepIndex (fx::kFilterType, proc.apvts.getRawParameterValue ("filterType")->load());
            txt = juce::String ("Cut filter   ") + (ft < 2 ? "low-pass " : "high-pass ") + (ft % 2 ? "12" : "6") + " dB/oct   "
                  + hz (fx::stepValue (fx::kOutFreq, proc.apvts.getRawParameterValue ("outFreq")->load()))
                  + (eqEnabled() ? "" : "   (EQ off)");
        }
        else if (shown >= 0)
        {
            const float gdb = eqValue (shown, "Gain");
            const juce::String type = fx::eqBandType (shown) == fx::eqLowShelf ? "Low shelf" : fx::eqBandType (shown) == fx::eqHighShelf ? "High shelf" : "Bell";
            txt = juce::String (shown + 1) + "  " + type + "   " + hz (eqValue (shown, "Freq")) + "   "
                  + (gdb > 0.0f ? "+" : "") + juce::String (gdb, 1) + " dB   Q " + juce::String (eqValue (shown, "Q"), 2);
        }
        if (txt.isNotEmpty())
        {
            g.setFont (font (10.0f, true));
            g.setColour (col::lcd);
            g.drawText (txt, plot.reduced (34.0f, 5.0f).removeFromTop (14.0f), juce::Justification::topLeft);
        }
    }

    if (proc.suspended.load())
    {
        g.setColour (col::textDim);
        g.setFont (font (10.0f));
        g.drawText ("idle", plot.reduced (6.0f).removeFromTop (14.0f), juce::Justification::topRight);
    }
}

void MeterArea::mouseDown (const juce::MouseEvent& e)
{
    if (const int b = bandAt (e.position); b == kFilterNode)
    {
        if (e.mods.isPopupMenu())
        {
            // choose the filter type right here (same as the four buttons below)
            auto* ftp = proc.apvts.getParameter ("filterType");
            const int cur = fx::stepIndex (fx::kFilterType, ftp->getValue());
            juce::PopupMenu m;
            m.addSectionHeader ("Cut filter");
            const char* names[] = { "Low-pass 6 dB/oct", "Low-pass 12 dB/oct", "High-pass 6 dB/oct", "High-pass 12 dB/oct" };
            for (int i = 0; i < 4; ++i)
                m.addItem (i + 1, names[i], true, i == cur);
            m.showMenuAsync (juce::PopupMenu::Options().withTargetScreenArea ({ e.getScreenX(), e.getScreenY(), 1, 1 }),
                             [this, ftp] (int r)
                             {
                                 if (r > 0)
                                 {
                                     switchEqOn();
                                     ftp->beginChangeGesture();
                                     ftp->setValueNotifyingHost (fx::normalisedForStep (fx::kFilterType, r - 1));
                                     ftp->endChangeGesture();
                                 }
                             });
            return;
        }
        dragBand = b;
        switchEqOn();
        outFreqParam()->beginChangeGesture();
        return;
    }
    else if (b >= 0)
    {
        dragBand = b;
        switchEqOn();
        eqParam (b, "Freq")->beginChangeGesture();
        eqParam (b, "Gain")->beginChangeGesture();
        return;
    }
    if (plotArea().contains (e.position))
    {
        proc.spectrumOn = ! proc.spectrumOn;
        std::fill (spectrum.begin(), spectrum.end(), -120.0f);
        repaint();
    }
}

void MeterArea::mouseDrag (const juce::MouseEvent& e)
{
    if (dragBand < 0)
        return;
    const auto r = plotArea();
    if (dragBand == kFilterNode)
    {
        // Out Freq has fixed steps: take the one nearest to the mouse
        const double want = freqForX (juce::jlimit (r.getX(), r.getRight(), e.position.x), r);
        int best = 0;
        double bestD = 1e9;
        for (int s = 0; s < fx::numSteps (fx::kOutFreq); ++s)
        {
            const double d = std::abs (std::log (fx::stepValue (fx::kOutFreq, fx::normalisedForStep (fx::kOutFreq, s)) / want));
            if (d < bestD) { bestD = d; best = s; }
        }
        outFreqParam()->setValueNotifyingHost (fx::normalisedForStep (fx::kOutFreq, best));
        repaint();
        return;
    }
    const float fine = e.mods.isCommandDown() ? 0.25f : 1.0f;
    const auto start = nodePosition (dragBand, r); // current position: move relative for fine mode
    const auto target = e.position;
    const float x = start.x + (target.x - start.x) * fine, y = start.y + (target.y - start.y) * fine;
    setEqValue (dragBand, "Freq", freqForX (juce::jlimit (r.getX(), r.getRight(), x), r));
    setEqValue (dragBand, "Gain", juce::jlimit (-ConcertPHXProcessor::kEqMaxGain, ConcertPHXProcessor::kEqMaxGain, gainForY (y, r)));
    repaint();
}

void MeterArea::mouseUp (const juce::MouseEvent&)
{
    if (dragBand == kFilterNode)
        outFreqParam()->endChangeGesture();
    else if (dragBand >= 0)
    {
        eqParam (dragBand, "Freq")->endChangeGesture();
        eqParam (dragBand, "Gain")->endChangeGesture();
    }
    dragBand = -1;
}

void MeterArea::mouseMove (const juce::MouseEvent& e)
{
    const int b = bandAt (e.position);
    if (b != hoverBand)
    {
        hoverBand = b;
        setMouseCursor (b >= 0 ? juce::MouseCursor::DraggingHandCursor : juce::MouseCursor::NormalCursor);
        repaint();
    }
}

void MeterArea::mouseDoubleClick (const juce::MouseEvent& e)
{
    const int b = bandAt (e.position);
    if (b == kFilterNode)
        outFreqParam()->setValueNotifyingHost (outFreqParam()->getDefaultValue());
    if (b < 0 || b == kFilterNode)
        return;
    for (auto* w : { "Freq", "Gain", "Q" })
        if (auto* p = eqParam (b, w))
            p->setValueNotifyingHost (p->getDefaultValue());
}

void MeterArea::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w)
{
    const int b = bandAt (e.position);
    if (b < 0)
        return;
    if (b == kFilterNode)
    {
        // mouse wheel steps through the four filter types
        auto* ftp = proc.apvts.getParameter ("filterType");
        const int cur = fx::stepIndex (fx::kFilterType, ftp->getValue());
        const int next = juce::jlimit (0, 3, cur + ((w.deltaY != 0 ? w.deltaY : w.deltaX) > 0 ? 1 : -1));
        if (next != cur)
        {
            switchEqOn();
            ftp->beginChangeGesture();
            ftp->setValueNotifyingHost (fx::normalisedForStep (fx::kFilterType, next));
            ftp->endChangeGesture();
        }
        return;
    }
    const float dir = (w.deltaY != 0 ? w.deltaY : w.deltaX) > 0 ? 1.0f : -1.0f;
    if (auto* p = eqParam (b, "Q"))
    {
        p->beginChangeGesture();
        setEqValue (b, "Q", eqValue (b, "Q") * std::pow (1.12f, dir));
        p->endChangeGesture();
    }
}

// ---------------------------------------------------------------------------
TapDisplay::TapDisplay (juce::AudioProcessorValueTreeState& s, Kind k) : state (s), kind (k)
{
    shownMs = targetMs();
}

float TapDisplay::targetMs() const
{
    const int timeParam = kind == envelope ? fx::kEnvTime : fx::kEarlyTime;
    return fx::stepValue (timeParam, state.getRawParameterValue (fx::paramInfo (timeParam).id)->load());
}

void TapDisplay::refresh()
{
    if (std::abs (targetMs() - shownMs) > 0.05f)
        startTimerHz (60);
    repaint();
}

void TapDisplay::timerCallback()
{
    const float t = targetMs();
    shownMs += (t - shownMs) * 0.22f;
    if (std::abs (t - shownMs) < 0.15f)
    {
        shownMs = t;
        stopTimer();
    }
    repaint();
}

void TapDisplay::paint (juce::Graphics& g)
{
    static constexpr float axisMs = 250.0f; // the Time control's range
    auto b = getLocalBounds().toFloat();
    drawPanel (g, b, 10.0f, false);
    const juce::String caption = kind == envelope ? "ENVELOPE" : "EARLY REFLECTIONS";
    g.setFont (capsFont (8.5f));
    g.setColour (col::lcd.withAlpha (0.75f));
    g.drawText (caption, b.reduced (14.0f, 7.0f).removeFromTop (12.0f), juce::Justification::topLeft);
    const float captionRight = b.getX() + 14.0f + juce::GlyphArrangement::getStringWidth (capsFont (8.5f), caption);
    float p[fx::kNumDspParams];
    for (int i = 0; i < fx::kNumDspParams; ++i)
        p[i] = state.getRawParameterValue (fx::paramInfo (i).id)->load();
    fx::Engine::Bar bars[32];
    const int n = kind == envelope ? fx::Engine::envelopeBars (p, bars, 32) : fx::Engine::earlyBars (p, bars, 32);

    auto area = b.reduced (16.0f, 0.0f).withTrimmedTop (22.0f).withTrimmedBottom (16.0f);
    auto xOf = [&] (float ms) { return area.getX() + area.getWidth() * ms / axisMs; };

    // scale: 0 - 250 ms
    g.setFont (font (9.0f));
    for (int ms = 0; ms <= 250; ms += 50)
    {
        const float x = xOf ((float) ms);
        g.setColour (col::accent.withAlpha (0.10f));
        g.drawVerticalLine ((int) x, area.getY(), area.getBottom());
        g.setColour (col::textFaint);
        const auto lab = ms == 250 ? juce::String ("250 ms") : juce::String (ms);
        g.drawText (lab, juce::Rectangle<float> (ms == 0 ? x : (ms == 250 ? x - 44.0f : x - 22.0f), area.getBottom() + 2.0f, 44.0f, 12.0f),
                    ms == 0 ? juce::Justification::centredLeft : (ms == 250 ? juce::Justification::centredRight : juce::Justification::centred));
    }
    g.setColour (col::accent.withAlpha (0.15f));
    g.drawHorizontalLine ((int) area.getBottom(), area.getX(), area.getRight());

    // the length of the pattern: a soft band up to its end, a marker with the time
    const float end = xOf (shownMs);
    g.setColour (col::accent.withAlpha (0.05f));
    g.fillRect (juce::Rectangle<float> (area.getX(), area.getY(), end - area.getX(), area.getHeight()));
    const float dash[] = { 2.0f, 3.0f };
    g.setColour (col::accent.withAlpha (0.5f));
    g.drawDashedLine ({ end, area.getY() - 2.0f, end, area.getBottom() }, dash, 2, 1.0f);
    g.setFont (fontMedium (10.0f));
    g.setColour (col::lcd);
    const bool roomRight = end < area.getRight() - 50.0f;
    const float lx = roomRight ? juce::jmax (end + 5.0f, captionRight + 10.0f) : end - 55.0f; // never on the caption
    g.drawText (juce::String (juce::roundToInt (shownMs)) + " ms", juce::Rectangle<float> (lx, b.getY() + 6.0f, 50.0f, 14.0f),
                roomRight ? juce::Justification::centredLeft : juce::Justification::centredRight);

    // bars, placed by their share of the (animated) length
    for (int i = 0; i < n; ++i)
    {
        const float x = area.getX() + bars[i].time * (end - area.getX());
        const float h = std::max (2.0f, bars[i].gain * area.getHeight());
        const auto c = col::accent.interpolatedWith (col::accentDeep, juce::jlimit (0.0f, 1.0f, bars[i].darkness));
        auto r = juce::Rectangle<float> (x - 1.5f, area.getBottom() - h, 3.0f, h);
        g.setColour (c.withAlpha (0.25f));
        g.fillRoundedRectangle (r.expanded (2.0f, 1.0f), 2.0f);
        g.setColour (c);
        g.fillRoundedRectangle (r, 1.5f);
    }
}

// ---------------------------------------------------------------------------
float DecayBalanceDisplay::raw (int id) const { return state.getRawParameterValue (fx::paramInfo (id).id)->load(); }

void DecayBalanceDisplay::paint (juce::Graphics& g)
{
    auto b = getLocalBounds().toFloat();
    drawPanel (g, b, 10.0f, false);
    const float xover = fx::stepValue (fx::kXoverFreq, raw (fx::kXoverFreq));
    const float damp = fx::stepValue (fx::kDampFreq, raw (fx::kDampFreq));
    const int lowMid = (int) std::lround (fx::stepValue (fx::kLowMidBalance, raw (fx::kLowMidBalance))); // 0 .. 100, 50 = even
    const int dampX = fx::stepIndex (fx::kDampFactor, raw (fx::kDampFactor));      // 0 dark .. 10 bright
    const float heard = fx::heardDecaySeconds (raw (fx::kReverbType), raw (fx::kReverbSize), raw (fx::kReverbTime));

    // captions
    g.setFont (capsFont (8.5f));
    g.setColour (col::lcd.withAlpha (0.75f));
    g.drawText ("DECAY BALANCE", b.reduced (14.0f, 7.0f).removeFromTop (12.0f), juce::Justification::topLeft);
    if (heard > 0.0f)
    {
        g.setFont (fontMedium (10.5f));
        g.setColour (col::lcd.withAlpha (0.85f));
        g.drawText (juce::String (juce::CharPointer_UTF8 ("mids \xe2\x89\x88 ")) + juce::String (heard, heard < 10.0f ? 2 : 1) + " s",
                    b.reduced (14.0f, 6.0f).removeFromTop (13.0f), juce::Justification::topRight);
    }

    auto plot = b.reduced (16.0f, 0.0f).withTrimmedTop (22.0f).withTrimmedBottom (7.0f);
    auto xOf = [&] (float f) { return plot.getX() + plot.getWidth() * std::log10 (f / 20.0f) / 3.0f; };
    const float mid = plot.getCentreY();
    // low band raised (Low +) or lowered (Mid +) below the crossover; treble falling above Damp Freq,
    // the faster the darker the Damping setting (square root: small settings stay visible)
    const float d = (float) (50 - lowMid) / 50.0f;
    const float lowOff = (d < 0.0f ? -1.0f : 1.0f) * std::sqrt (std::abs (d)) * plot.getHeight() * 0.48f;
    const float depth = (0.15f + 0.85f * (float) (10 - dampX) / 10.0f) * plot.getHeight() * 0.5f;
    auto yOf = [&] (float f)
    {
        const float low = lowOff / (1.0f + std::pow (f / xover, 2.0f));
        const float hi = depth * std::log1p (std::pow (f / damp, 2.0f)) / std::log1p (std::pow (20000.0f / damp, 2.0f));
        return juce::jlimit (plot.getY(), plot.getBottom(), mid - low + hi);
    };
    juce::Path curve, fill;
    fill.startNewSubPath (plot.getX(), plot.getBottom());
    for (int px = 0; px <= (int) plot.getWidth(); px += 2)
    {
        const float f = 20.0f * std::pow (1000.0f, (float) px / plot.getWidth());
        const float x = plot.getX() + (float) px, y = yOf (f);
        if (px == 0) curve.startNewSubPath (x, y); else curve.lineTo (x, y);
        fill.lineTo (x, y);
    }
    fill.lineTo (plot.getRight(), plot.getBottom());
    fill.closeSubPath();
    g.setGradientFill (juce::ColourGradient (col::accent.withAlpha (0.22f), 0, plot.getY(), col::accent.withAlpha (0.02f), 0, plot.getBottom(), false));
    g.fillPath (fill);
    g.setColour (col::accent);
    g.strokePath (curve, juce::PathStrokeType (2.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    // markers for the two corner frequencies
    auto marker = [&] (float f, const juce::String& name)
    {
        const float x = xOf (f);
        const float dash[] = { 2.0f, 3.0f };
        g.setColour (col::textDim.withAlpha (0.45f));
        g.drawDashedLine ({ x, plot.getY(), x, plot.getBottom() }, dash, 2, 1.0f);
        g.setColour (col::textDim);
        g.setFont (font (9.5f));
        const bool right = x > plot.getRight() - 70.0f;
        g.drawText (name, juce::Rectangle<float> (right ? x - 74.0f : x + 5.0f, plot.getY() - 1.0f, 70.0f, 12.0f),
                    right ? juce::Justification::centredRight : juce::Justification::centredLeft);
    };
    marker (xover, juce::String (fx::displayText (fx::kXoverFreq, raw (fx::kXoverFreq))));
    marker (damp, juce::String (fx::displayText (fx::kDampFreq, raw (fx::kDampFreq))));
}

} // namespace ui
