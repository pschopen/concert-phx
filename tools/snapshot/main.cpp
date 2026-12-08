// Concert-PHX - open source algorithmic reverb
// Copyright (C) 2026 pschopen, GPL-3.0-or-later

// Renders the editor offscreen to PNG files (for UI checks without a host).
#include "PluginEditor.h"
#include "PluginProcessor.h"

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;
    const juce::File outDir (argc > 1 ? juce::String (argv[1]) : juce::File::getCurrentWorkingDirectory().getFullPathName());
    ConcertPHXProcessor proc;
    proc.prepareToPlay (48000.0, 512);
    std::unique_ptr<juce::AudioProcessorEditor> ed (proc.createEditor());
    auto save = [&] (const juce::String& name)
    {

        auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 2.0f);
        juce::PNGImageFormat png;
        auto f = outDir.getChildFile (name + ".png");
        f.deleteFile();
        juce::FileOutputStream os (f);
        png.writeImageToStream (img, os);
    };
    auto* fe = dynamic_cast<ConcertPHXEditor*> (ed.get());
    (void) fe;
    for (int page = 0; page < 4; ++page)
    {
        proc.subpage = page;
        ed.reset (proc.createEditor());
        save ("page" + juce::String (page));
    }
    std::function<juce::Button* (juce::Component*, const juce::String&)> findButton =
        [&] (juce::Component* c, const juce::String& text) -> juce::Button*
    {
        if (auto* b = dynamic_cast<juce::Button*> (c))
            if (b->getButtonText() == text) return b;
        for (auto* ch : c->getChildren())
            if (auto* r = findButton (ch, text)) return r;
        return nullptr;
    };
    for (auto [btn, name] : { std::pair<const char*, const char*> { "Store", "store" }, { "Pref", "pref" } })
    {
        ed.reset (proc.createEditor());
        if (auto* b = findButton (ed.get(), btn)) if (b->onClick) b->onClick();
        save (name);
    }
    if (auto* prm = proc.apvts.getParameter (fx::paramInfo (fx::kReverbTime).id)) // edited: Reload / Compare appear
    {
        const float v0 = prm->getValue();
        prm->setValueNotifyingHost (juce::jmin (1.0f, v0 + 0.05f));
        ed.reset (proc.createEditor());
        save ("edited");
        prm->setValueNotifyingHost (v0);
    }
    proc.uiScale = 2.0f;
    ed.reset (proc.createEditor());
    save ("zoom");
    proc.uiScale = 1.37f; // any size in between
    ed.reset (proc.createEditor());
    save ("scale137");
    ed->setSize (1200, 500); // a host ignoring the aspect ratio
    save ("scale_offaspect");
    proc.uiScale = 1.0f;

    // EQ with a few bands moved
    auto setEq = [&] (const juce::String& id, float v)
    {
        if (auto* prm = dynamic_cast<juce::RangedAudioParameter*> (proc.apvts.getParameter (id)))
            prm->setValueNotifyingHost (prm->convertTo0to1 (v));
    };
    setEq ("eq1Gain", -6.0f);
    setEq ("eq2Freq", 250.0f); setEq ("eq2Gain", 4.0f);
    setEq ("eq3Gain", -3.0f);
    setEq ("eq4Freq", 4000.0f); setEq ("eq4Gain", 7.0f); setEq ("eq4Q", 2.0f);
    setEq ("eq5Gain", -9.0f);
    ed.reset (proc.createEditor());
    save ("eq");
    setEq (ConcertPHXProcessor::kEqOnId, 0.0f);
    ed.reset (proc.createEditor());
    save ("eq_off");
    setEq (ConcertPHXProcessor::kEqOnId, 1.0f);

    // output filter at 2 kHz, gentle (6 dB/oct) and steep (12 dB/oct), with the same EQ
    {
        int best = 0;
        double bestD = 1e9;
        for (int st = 0; st < fx::numSteps (fx::kOutFreq); ++st)
        {
            const double d = std::abs (std::log (fx::stepValue (fx::kOutFreq, fx::normalisedForStep (fx::kOutFreq, st)) / 2000.0));
            if (d < bestD) { bestD = d; best = st; }
        }
        proc.setValue (fx::kOutFreq, fx::normalisedForStep (fx::kOutFreq, best));
        const char* names[] = { "filter_lp6", "filter_lp12", "filter_hp6", "filter_hp12" };
        for (int type = 0; type < 4; ++type)
        {
            if (type == 2)
            {
                // high-pass: corner at 300 Hz
                best = 0; bestD = 1e9;
                for (int st = 0; st < fx::numSteps (fx::kOutFreq); ++st)
                {
                    const double d = std::abs (std::log (fx::stepValue (fx::kOutFreq, fx::normalisedForStep (fx::kOutFreq, st)) / 300.0));
                    if (d < bestD) { bestD = d; best = st; }
                }
                proc.setValue (fx::kOutFreq, fx::normalisedForStep (fx::kOutFreq, best));
            }
            proc.setValue (fx::kFilterType, fx::normalisedForStep (fx::kFilterType, type));
            ed.reset (proc.createEditor());
            save (names[type]);
        }
    }

    // a few factory presets as they come (EQ bands flat, only their output filter)
    for (auto [name, file] : { std::pair<const char*, const char*> { "Dark Plate", "preset_lp6" },
                               { "Lo-Fi Plate", "preset_lp12" },
                               { "Thin Wash", "preset_hp12" } })
        if (auto* pr = PresetLibrary::get().find (name))
        {
            proc.loadPreset (*pr, pr->keywords.isEmpty() ? juce::String ("All Presets") : pr->keywords[0]);
            ed.reset (proc.createEditor());
            save (file);
        }

    // sound check: reverb of white noise, energy around 4 kHz with the 4 kHz band at +12 dB against flat
    auto bandEnergy = [&] (float gainDb)
    {
        setEq ("eq1Gain", 0); setEq ("eq2Gain", 0); setEq ("eq3Gain", 0); setEq ("eq5Gain", 0);
        setEq ("eq4Freq", 4000.0f); setEq ("eq4Q", 2.0f); setEq ("eq4Gain", gainDb);
        ConcertPHXProcessor p2;
        juce::MemoryBlock st;
        proc.getStateInformation (st);
        p2.setStateInformation (st.getData(), (int) st.getSize());
        p2.setValue (fx::kMix, 1.0f); // reverb only
        p2.prepareToPlay (48000.0, 512);
        juce::Random rnd (1);
        juce::AudioBuffer<float> buf (2, 512);
        juce::MidiBuffer midi;
        std::vector<float> out;
        for (int blk = 0; blk < 200; ++blk)
        {
            for (int c = 0; c < 2; ++c)
                for (int i = 0; i < 512; ++i)
                    buf.setSample (c, i, rnd.nextFloat() * 0.2f - 0.1f);
            p2.processBlock (buf, midi);
            if (blk >= 100)
                for (int i = 0; i < 512; ++i) out.push_back (buf.getSample (0, i));
        }
        // energy of a 4 kHz band (2nd order band-pass)
        const double w = 2.0 * juce::MathConstants<double>::pi * 4000.0 / 48000.0, al = std::sin (w) / (2.0 * 4.0);
        const double b0 = al / (1 + al), a1 = -2 * std::cos (w) / (1 + al), a2 = (1 - al) / (1 + al);
        double x1 = 0, x2 = 0, y1 = 0, y2 = 0, e = 0;
        for (float x : out)
        {
            const double y = b0 * x - b0 * x2 - a1 * y1 - a2 * y2;
            x2 = x1; x1 = x; y2 = y1; y1 = y;
            e += y * y;
        }
        return 10.0 * std::log10 (e + 1e-30);
    };
    const double flat = bandEnergy (0.0f), boost = bandEnergy (12.0f);
    std::printf ("EQ check: 4 kHz band, +12 dB setting -> %+.1f dB measured\n", boost - flat);

    // preset round trip with the EQ
    int failures = 0;
    auto check = [&] (bool ok, const char* what) { std::printf ("  %s  %s\n", ok ? "ok  " : "FAIL", what); failures += ok ? 0 : 1; };

    // the EQ switch bypasses the cut filter too: steep low-pass at its lowest frequency, 4 kHz energy on vs off
    {
        setEq ("eq4Gain", 0.0f);
        auto* ft = proc.apvts.getParameter ("filterType");
        auto* of = proc.apvts.getParameter ("outFreq");
        const float ftOld = ft->getValue(), ofOld = of->getValue();
        ft->setValueNotifyingHost (fx::normalisedForStep (fx::kFilterType, 1));
        of->setValueNotifyingHost (fx::normalisedForStep (fx::kOutFreq, 0));
        const double cut = bandEnergy (0.0f);
        setEq (ConcertPHXProcessor::kEqOnId, 0.0f);
        const double bypass = bandEnergy (0.0f);
        setEq (ConcertPHXProcessor::kEqOnId, 1.0f);
        std::printf ("EQ switch: 4 kHz with LP 12 at %.0f Hz -> %+.1f dB when the EQ is switched off\n",
                     fx::stepValue (fx::kOutFreq, of->getValue()), bypass - cut);
        check (bypass - cut > 20.0, "EQ off bypasses the cut filter");
        ft->setValueNotifyingHost (ftOld);
        of->setValueNotifyingHost (ofOld);
    }
    auto gain3 = [&] (ConcertPHXProcessor& pr) { return pr.currentEq().bands[2].gainDb; };
    auto& lib = PresetLibrary::get();
    const juce::String testName = "__eq_selftest__";
    ConcertPHXProcessor t;
    t.prepareToPlay (48000.0, 512);
    const auto* factory = lib.find ("Concert Hall");
    check (factory != nullptr, "factory preset found");
    if (factory != nullptr)
    {
        t.loadPreset (*factory, "Essentials");
        check (! t.isModified(), "factory preset loaded: not modified");
        setEq ("eq3Gain", 0); // (on the other processor) no effect here
        auto* g3 = dynamic_cast<juce::RangedAudioParameter*> (t.apvts.getParameter ("eq3Gain"));
        g3->setValueNotifyingHost (g3->convertTo0to1 (5.0f));
        check (std::abs (gain3 (t) - 5.0) < 0.01, "band 3 set to +5 dB");
        check (t.isModified(), "EQ change counts as modified");
        t.setComparing (true);
        check (std::abs (gain3 (t)) < 0.01, "compare shows the preset's flat EQ");
        t.setComparing (false);
        check (std::abs (gain3 (t) - 5.0) < 0.01, "compare off restores the edit");
        lib.saveUser (testName, {}, t.currentValues(), t.currentEq(), true);
        const auto* user = lib.find (testName, true);
        check (user != nullptr && std::abs (user->eq.bands[2].gainDb - 5.0) < 0.01, "user preset stores the EQ");
        t.apvts.getParameter (ConcertPHXProcessor::kEqOnId)->setValueNotifyingHost (0.0f);
        t.loadPreset (*factory, "Essentials");
        check (std::abs (gain3 (t)) < 0.01, "factory preset resets the bands to flat");
        check (t.currentEq().on, "factory preset switches the EQ back on");
        user = lib.find (testName, true);
        if (user != nullptr)
        {
            t.loadPreset (*user, PresetLibrary::kUser);
            check (std::abs (gain3 (t) - 5.0) < 0.01 && ! t.isModified(), "user preset brings its EQ back");
            g3->setValueNotifyingHost (g3->convertTo0to1 (-3.0f));
            t.reloadPreset();
            check (std::abs (gain3 (t) - 5.0) < 0.01, "reload restores the preset's EQ");
        }
        juce::MemoryBlock st;
        t.getStateInformation (st);
        ConcertPHXProcessor t2;
        t2.setStateInformation (st.getData(), (int) st.getSize());
        check (t2.currentEq().sameAs (t.currentEq()) && t2.presetEq.sameAs (t.presetEq), "session state keeps EQ and preset EQ");
        lib.deleteUser ({ testName });
        check (lib.find (testName, true) == nullptr, "test preset removed again");
    }
    // PhoenixVerb user presets: normalised numbers and display texts are both understood
    {
        const char* attr[fx::kNumDspParams] = { "Mix", "Diffusion", "Diffuser_Type", "Diffuser_Size", "Predelay", "Early_Attack",
            "Early_Time", "Early_Slope", "Envelope_Attack", "Envelope_Time", "Envelope_Slope", "Reverb_Size", "Reverb_Time",
            "Xover_Frequency", "Low_Mid_Balance", "Damp_Frequency", "Damping_Factor", "Early_Level", "Reverb_Level", "Width",
            "Output_Filter_Type", "Out_Frequency" };
        auto tmp = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("concertphx_pv_test");
        tmp.createDirectory();
        const auto* ref = lib.find ("Large Hall");
        check (ref != nullptr, "Large Hall exists");
        if (ref != nullptr)
        {
            juce::XmlElement a ("PhoenixVerb");
            a.setAttribute ("PLUGIN_FILE_VERSION", 2);
            a.setAttribute ("PLUGIN_NAME", "PhoenixVerb");
            a.setAttribute ("PRESET_NAME", "__pv_numbers__");
            a.setAttribute ("KEYWORD_0", "My Halls");
            for (int i = 0; i < fx::kNumDspParams; ++i)
                a.setAttribute (attr[i], juce::String (ref->values[(size_t) i], 6));
            a.writeTo (tmp.getChildFile ("User_0001.xml"));

            // the same in the older display texts
            const char* txt[fx::kNumDspParams] = { "Wet", "65%", "Hall", "1.50 x", "26 ms", "40", "102 ms", "3500 Hz", "46",
                "114 ms", "2700 Hz", "38.0 Meters", "2.90 seconds", "400 Hz", "36 (Low)", "4500 Hz", "Darkest", "-5.0 db",
                "OFF", "Plus", "Lowpass 12 dB", "9500 Hz" };
            juce::XmlElement b ("PhoenixVerb");
            b.setAttribute ("PLUGIN_NAME", "PhoenixVerb");
            b.setAttribute ("PRESET_NAME", "__pv_texts__");
            for (int i = 0; i < fx::kNumDspParams; ++i)
                b.setAttribute (attr[i], txt[i]);
            b.writeTo (tmp.getChildFile ("User_0002.xml"));

            const int n = lib.importFiles ({ tmp.getChildFile ("User_0001.xml"), tmp.getChildFile ("User_0002.xml") }, true);
            check (n == 2, "two PhoenixVerb presets imported");
            const auto* pa = lib.find ("__pv_numbers__", true);
            bool same = pa != nullptr;
            if (pa != nullptr)
                for (int i = 0; i < fx::kNumDspParams; ++i)
                    same = same && fx::stepIndex (i, pa->values[(size_t) i]) == fx::stepIndex (i, ref->values[(size_t) i]);
            check (same, "normalised PhoenixVerb values arrive unchanged");
            check (pa != nullptr && pa->keywords.contains ("My Halls") && pa->keywords.contains ("PhoenixVerb"), "its keywords are kept, plus PhoenixVerb");
            const auto* pb = lib.find ("__pv_texts__", true);
            juce::String got;
            if (pb != nullptr)
                for (int i = 0; i < fx::kNumDspParams; ++i)
                    got << fx::displayText (i, pb->values[(size_t) i]) << (i + 1 < fx::kNumDspParams ? " | " : "");
            std::printf ("    texts read as: %s\n", got.toRawUTF8());
            const juce::String want = "Wet | 65 % | Hall | x1.50 | 26 ms | 40 | 102 ms | 3.50 kHz | 46 | 114 ms | 2.70 kHz | 38 m | 2.90 s | "
                                      "400 Hz | Low +14 | 4.50 kHz | 0 (dark) | -5.0 dB | Off | More | Low-pass 12 | 9.50 kHz";
            check (got == want, "PhoenixVerb display texts converted");
            lib.deleteUser ({ "__pv_numbers__", "__pv_texts__" });
        }
        tmp.deleteRecursively();
    }

    // every display text, typed back in, gives the same step
    {
        int bad = 0;
        for (int prm = 0; prm < fx::kNumDspParams; ++prm)
            for (int st = 0; st < fx::numSteps (prm); ++st)
            {
                const float v = fx::normalisedForStep (prm, st);
                const auto txt = fx::displayText (prm, v);
                const float back = fx::normalisedFromText (prm, txt);
                if (back < 0.0f || fx::displayText (prm, back) != txt)
                {
                    if (bad < 5) std::printf ("    %s: \"%s\" -> %s\n", fx::paramInfo (prm).id, txt.c_str(),
                                              back < 0.0f ? "not parsed" : fx::displayText (prm, back).c_str());
                    ++bad;
                }
            }
        check (bad == 0, "display texts parse back to the same value");
    }

    // preview of the preset menu as the look and feel draws it (a real menu needs a running app)
    {
        ui::LookAndFeel lnf;
        const int w = 220, rowH = 26, pad = 6;
        const juce::StringArray items { "Small Hall", "Medium Hall", "Large Hall", "Concert Hall", "Grand Concert Hall", "", "Opera House" };
        juce::Image img (juce::Image::ARGB, w * 2, (items.size() * rowH + 2 * pad) * 2, true);
        juce::Graphics g (img);
        g.addTransform (juce::AffineTransform::scale (2.0f));
        lnf.drawPopupMenuBackground (g, w, items.size() * rowH + 2 * pad);
        for (int i = 0; i < items.size(); ++i)
        {
            const juce::Rectangle<int> r (0, pad + i * rowH, w, rowH);
            const bool sep = items[i].isEmpty();
            lnf.drawPopupMenuItem (g, sep ? r.withSizeKeepingCentre (w, 9) : r, sep, true, i == 1, i == 3, false, items[i], {}, nullptr, nullptr);
        }
        auto f = outDir.getChildFile ("menu.png");
        f.deleteFile();
        juce::FileOutputStream os (f);
        juce::PNGImageFormat().writeImageToStream (img, os);
    }

    std::printf ("preset/EQ tests: %s\n", failures == 0 ? "all passed" : "FAILED");
    return failures == 0 ? 0 : 1;
}
