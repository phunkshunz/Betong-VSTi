#include "PluginEditor.h"
#include "Presets.h"

// Cmd på Mac, Ctrl på Windows (JUCE:s isCommandDown följer samma regel)
#if JUCE_MAC
 #define CMD_KEY "Cmd"
#else
 #define CMD_KEY "Ctrl"
#endif

using namespace BetongColours;
using namespace betong;

namespace
{
const juce::StringArray kChopModes { "Anslag", juce::String::fromUTF8 ("Jämnt 8"), juce::String::fromUTF8 ("Jämnt 16") };

juce::String upper (const juce::String& t)
{
    return t.toUpperCase().replace (utf8 ("å"), utf8 ("Å")).replace (utf8 ("ä"), utf8 ("Ä")).replace (utf8 ("ö"), utf8 ("Ö"));
}

juce::String padName (BetongProcessor& p, int pad)
{
    auto info = p.getPad (pad);
    return info.sample ? info.sample->name : utf8 ("Tom");
}

void styleIncDec (juce::Slider& s)
{
    s.setSliderStyle (juce::Slider::IncDecButtons);
    s.setTextBoxStyle (juce::Slider::TextBoxLeft, false, 26, 20);
    s.setIncDecButtonsMode (juce::Slider::incDecButtonsDraggable_Vertical);
    s.setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    s.setColour (juce::TextButton::buttonColourId, raised);
}
} // namespace

//==============================================================================
void DiceButton::paintButton (juce::Graphics& g, bool over, bool down)
{
    auto r = getLocalBounds().toFloat().reduced (0.5f);
    auto bg = solid ? sodium : raised;
    if (down) bg = bg.brighter (0.15f); else if (over) bg = bg.brighter (0.07f);
    g.setColour (bg); g.fillRoundedRectangle (r, 4.0f);
    g.setColour (sodium); g.drawRoundedRectangle (r, 4.0f, 1.0f);

    const auto fg = solid ? ground : sodium;
    auto icon = r.removeFromLeft (r.getHeight() * 0.9f).reduced (r.getHeight() * 0.25f);
    g.setColour (fg);
    g.drawRoundedRectangle (icon, 2.5f, 1.4f);
    const float d = icon.getWidth() * 0.16f;
    for (auto pt : { icon.getCentre(), icon.getTopLeft() + juce::Point<float> (icon.getWidth() * 0.28f, icon.getHeight() * 0.28f),
                     icon.getBottomRight() - juce::Point<float> (icon.getWidth() * 0.28f, icon.getHeight() * 0.28f) })
        g.fillEllipse (juce::Rectangle<float> (d, d).withCentre (pt));
    g.setFont (juce::FontOptions (11.5f, juce::Font::bold));
    g.drawText (getName(), r.withTrimmedRight (4), juce::Justification::centredLeft, false);
}

//==============================================================================
// Vågform

void WaveView::rebuildPeaks (const Sample& s)
{
    peaksFor = &s;
    const int cols = juce::jmax (1, getWidth());
    peaks.assign ((size_t) cols, { 0.0f, 0.0f });
    const int len = s.data.getNumSamples();
    const float* d = s.data.getReadPointer (0);
    for (int c = 0; c < cols; ++c)
    {
        const int a = (int) ((juce::int64) len * c / cols), b = juce::jmax (a + 1, (int) ((juce::int64) len * (c + 1) / cols));
        float lo = 0, hi = 0;
        for (int i = a; i < b && i < len; i += juce::jmax (1, (b - a) / 64))
        { lo = juce::jmin (lo, d[i]); hi = juce::jmax (hi, d[i]); }
        peaks[(size_t) c] = { lo, hi };
    }
}

float WaveView::xForSample (int s, int len) const { return len > 0 ? (float) getWidth() * (float) s / (float) len : 0.0f; }
int WaveView::sampleForX (float x, int len) const { return juce::jlimit (0, len, (int) ((double) x / getWidth() * len)); }

void WaveView::paint (juce::Graphics& g)
{
    g.setColour (juce::Colour (0xff141516));
    g.fillRoundedRectangle (getLocalBounds().toFloat(), 3.0f);

    auto info = proc.getPad (proc.selectedPad);
    if (! info.sample)
    {
        g.setColour (muted); g.setFont (juce::FontOptions (12.0f));
        g.drawText (utf8 ("Dra in ett ljud här, eller välj i biblioteket"), getLocalBounds(), juce::Justification::centred);
        return;
    }
    if (peaksFor != info.sample.get() || (int) peaks.size() != getWidth()) rebuildPeaks (*info.sample);

    const int len = info.sample->data.getNumSamples();
    const float mid = getHeight() * 0.5f, scale = getHeight() * 0.46f;
    const float x0 = xForSample (info.start, len), x1 = xForSample (info.end, len);
    g.setColour (sodium.withAlpha (0.08f));
    g.fillRect (juce::Rectangle<float> (x0, 0, x1 - x0, (float) getHeight()));

    for (int c = 0; c < (int) peaks.size(); ++c)
    {
        const bool inSlice = c >= (int) x0 && c <= (int) x1;
        g.setColour (inSlice ? sodium : juce::Colour (0xff5b5f63));
        const auto [lo, hi] = peaks[(size_t) c];
        g.fillRect ((float) c, mid - hi * scale, 1.0f, juce::jmax (1.0f, (hi - lo) * scale));
    }

    // markeringar för alla pads som använder samma ljud
    g.setFont (juce::FontOptions (9.0f, juce::Font::bold));
    for (int p = 0; p < kPads; ++p)
    {
        auto pi = proc.getPad (p);
        if (pi.sample != info.sample) continue;
        const float x = xForSample (pi.start, len);
        g.setColour (p == proc.selectedPad ? sodium : muted);
        g.fillRect (x, 0.0f, 1.0f, (float) getHeight());
        g.drawText (juce::String (p + 1), juce::Rectangle<float> (x + 2, 1, 20, 11), juce::Justification::left);
    }
    g.setColour (sodium);
    g.fillRect (x1 - 1.0f, 0.0f, 2.0f, (float) getHeight());
}

void WaveView::mouseMove (const juce::MouseEvent& e)
{
    auto info = proc.getPad (proc.selectedPad);
    if (! info.sample) return;
    const int len = info.sample->data.getNumSamples();
    const bool near = std::abs (e.position.x - xForSample (info.start, len)) < 6 || std::abs (e.position.x - xForSample (info.end, len)) < 6;
    setMouseCursor (near ? juce::MouseCursor::LeftRightResizeCursor : juce::MouseCursor::NormalCursor);
}

void WaveView::mouseDown (const juce::MouseEvent& e)
{
    auto info = proc.getPad (proc.selectedPad);
    dragEdge = 0;
    if (! info.sample) return;
    const int len = info.sample->data.getNumSamples();
    const float ds = std::abs (e.position.x - xForSample (info.start, len));
    const float de = std::abs (e.position.x - xForSample (info.end, len));
    if (ds < 8 || de < 8) dragEdge = ds <= de ? 1 : 2;
    else proc.triggerPad (proc.selectedPad); // klick i vågformen = provlyssna
}

void WaveView::mouseDrag (const juce::MouseEvent& e)
{
    if (dragEdge == 0) return;
    auto info = proc.getPad (proc.selectedPad);
    if (! info.sample) return;
    const int len = info.sample->data.getNumSamples();
    const int s = sampleForX (e.position.x, len);
    if (dragEdge == 1) proc.setPadRange (proc.selectedPad, juce::jmin (s, info.end - 64), info.end);
    else proc.setPadRange (proc.selectedPad, info.start, juce::jmax (s, info.start + 64));
    repaint();
}

void WaveView::filesDropped (const juce::StringArray& files, int, int)
{
    if (! files.isEmpty() && proc.loadFileToPad (proc.selectedPad, juce::File (files[0])))
        proc.triggerPad (proc.selectedPad);
    repaint();
}

//==============================================================================
// Pads

juce::Rectangle<int> PadGrid::padBounds (int i) const
{
    const int cols = 8, gap = 6;
    const int w = (getWidth() - gap * (cols - 1)) / cols;
    const int h = (getHeight() - gap) / 2;
    return { (i % cols) * (w + gap), (i / cols) * (h + gap), w, h };
}

int PadGrid::padAt (juce::Point<int> p) const
{
    for (int i = 0; i < kPads; ++i) if (padBounds (i).contains (p)) return i;
    return -1;
}

void PadGrid::tick()
{
    bool dirty = false;
    for (int i = 0; i < kPads; ++i)
    {
        const int h = proc.padHits[(size_t) i].load();
        if (h != seenHits[(size_t) i]) { seenHits[(size_t) i] = h; flash[(size_t) i] = 1.0f; dirty = true; }
        else if (flash[(size_t) i] > 0) { flash[(size_t) i] = juce::jmax (0.0f, flash[(size_t) i] - 0.15f); dirty = true; }
    }
    if (dirty) repaint();
}

void PadGrid::paint (juce::Graphics& g)
{
    const auto pat = proc.getPattern();
    for (int i = 0; i < kPads; ++i)
    {
        auto r = padBounds (i).toFloat();
        int laneIdx = -1;
        for (int l = 0; l < kLanes; ++l) if (pat.lanes[(size_t) l].pad == i) { laneIdx = l; break; }
        const auto col = laneIdx >= 0 ? BetongColours::lane (laneIdx) : juce::Colour (0xff5b5f63);

        g.setColour (raised.interpolatedWith (col, flash[(size_t) i] * 0.45f));
        g.fillRoundedRectangle (r, 4.0f);
        g.setColour (i == proc.selectedPad ? sodium : line2);
        g.drawRoundedRectangle (r.reduced (0.5f), 4.0f, i == proc.selectedPad ? 2.0f : 1.0f);

        auto inner = r.reduced (7.0f, 6.0f);
        g.setColour (col);
        g.fillRoundedRectangle (inner.removeFromTop (4.0f), 2.0f);
        g.setColour (muted);
        g.setFont (juce::FontOptions (9.0f));
        g.drawText ("PAD " + juce::String (i + 1) + (laneIdx >= 0 ? utf8 (" · SPÅR ") + juce::String (laneIdx + 1) : juce::String()),
                    inner.removeFromBottom (12.0f), juce::Justification::bottomLeft, true);
        g.setColour (text);
        g.setFont (juce::FontOptions (11.0f, juce::Font::bold));
        g.drawFittedText (padName (proc, i), inner.toNearestInt().withTrimmedTop (2), juce::Justification::topLeft, 3, 0.85f);
    }
}

void PadGrid::mouseDown (const juce::MouseEvent& e)
{
    const int pad = padAt (e.getPosition());
    if (pad < 0) return;
    proc.selectedPad = pad;
    const auto pat = proc.getPattern();
    for (int l = 0; l < kLanes; ++l) if (pat.lanes[(size_t) l].pad == pad) { proc.selectedLane = l; break; }
    if (e.mods.isPopupMenu()) showPadMenu (pad);
    else proc.triggerPad (pad);
    if (selectChanged) selectChanged();
    repaint();
}

void PadGrid::showPadMenu (int pad)
{
    juce::PopupMenu m;
    auto& lib = proc.library();
    const auto names = lib.getNames();
    for (auto& cat : kCategories)
    {
        juce::PopupMenu sub;
        for (int i = 0; i < names.size(); ++i)
            if (BuiltInLibrary::categoryOf (names[i]) == cat.prefix)
                sub.addItem (1000 + i, BuiltInLibrary::displayName (names[i]));
        m.addSubMenu (utf8 (cat.name), sub);
    }
    m.addSeparator();
    m.addItem (1, utf8 ("Ladda fil..."));
    m.addItem (2, utf8 ("Hacka detta ljud till alla pads"));
    m.addItem (3, utf8 ("SLÄPP IN: kit och mönster ur detta ljud"));

    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withMousePosition(),
                     [this, pad, names] (int r)
                     {
                         if (r >= 1000) { proc.loadBuiltInToPad (pad, names[r - 1000]); proc.triggerPad (pad); }
                         else if (r == 1)
                         {
                             chooser = std::make_unique<juce::FileChooser> (utf8 ("Välj ett ljud"), juce::File(), BetongProcessor::audioWildcard);
                             chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                                                   [this, pad] (const juce::FileChooser& fc)
                                                   {
                                                       if (fc.getResult().existsAsFile() && proc.loadFileToPad (pad, fc.getResult()))
                                                           proc.triggerPad (pad);
                                                       if (selectChanged) selectChanged();
                                                   });
                         }
                         else if (r == 2) proc.chopToPads (pad, 0, 0.6f);
                         else if (r == 3) proc.slappInPad (pad);
                         if (selectChanged) selectChanged();
                     });
}

void PadGrid::filesDropped (const juce::StringArray& files, int x, int y)
{
    int pad = padAt ({ x, y });
    if (pad < 0) pad = proc.selectedPad;
    // flera filer fyller pads i ordning
    for (int i = 0; i < files.size() && pad + i < kPads; ++i)
        proc.loadFileToPad (pad + i, juce::File (files[i]));
    proc.selectedPad = pad;
    proc.triggerPad (pad);
    if (selectChanged) selectChanged();
}

//==============================================================================
// Bibliotek

LibraryPanel::LibraryPanel (BetongProcessor& p, std::function<void()> onLoaded) : proc (p), loaded (std::move (onLoaded))
{
    addFolder.setButtonText (utf8 ("+ Lägg till mapp"));
    removeFolder.setButtonText (utf8 ("Ta bort mapp"));
    closeButton.setButtonText (utf8 ("Stäng"));
    for (auto* b : { &addFolder, &removeFolder, &closeButton }) addAndMakeVisible (*b);
    folderBox.setTextWhenNothingSelected (utf8 ("Inga egna mappar ännu"));
    addAndMakeVisible (folderBox);

    catList.setModel (&catsModel);
    itemList.setModel (this);
    for (auto* l : { &catList, &itemList })
    {
        l->setRowHeight (22);
        l->setColour (juce::ListBox::backgroundColourId, raised);
        addAndMakeVisible (*l);
    }

    closeButton.onClick = [this] { setVisible (false); };
    addFolder.onClick = [this]
    {
        chooser = std::make_unique<juce::FileChooser> (utf8 ("Välj en mapp med samplingar"));
        chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectDirectories,
                              [this] (const juce::FileChooser& fc)
                              {
                                  if (fc.getResult().isDirectory())
                                  {
                                      proc.addSampleFolder (fc.getResult());
                                      refresh();
                                      selectCategory ((int) std::size (kCategories));
                                  }
                              });
    };
    removeFolder.onClick = [this]
    {
        if (folderBox.getSelectedItemIndex() >= 0) { proc.removeSampleFolder (folderBox.getText()); refresh(); selectCategory (category); }
    };
    refresh();
    selectCategory (0);
}

void LibraryPanel::refresh()
{
    const auto folders = proc.getSampleFolders();
    folderBox.clear (juce::dontSendNotification);
    folderBox.addItemList (folders, 1);
    if (! folders.isEmpty()) folderBox.setSelectedItemIndex (folders.size() - 1, juce::dontSendNotification);
    removeFolder.setEnabled (! folders.isEmpty());
    catList.updateContent();
}

void LibraryPanel::selectCategory (int index)
{
    category = index;
    builtInItems.clear(); fileItems.clear();
    if (index < (int) std::size (kCategories)) builtInItems = proc.library().getNamesInCategory (kCategories[index].prefix);
    else fileItems = proc.scanSampleFolders();
    catList.selectRow (index, true, true);
    itemList.updateContent();
    itemList.repaint();
}

int LibraryPanel::Cats::getNumRows() { return (int) std::size (kCategories) + 1; }

void LibraryPanel::Cats::paintListBoxItem (int row, juce::Graphics& g, int w, int h, bool selected)
{
    if (selected) { g.setColour (sodium.withAlpha (0.18f)); g.fillRect (0, 0, w, h); g.setColour (sodium); g.fillRect (0, 0, 3, h); }
    g.setColour (selected ? sodium : text);
    g.setFont (juce::FontOptions (12.0f, juce::Font::bold));
    const auto name = row < (int) std::size (kCategories) ? utf8 (kCategories[row].name) : utf8 ("Egna mappar");
    g.drawText (name, 10, 0, w - 12, h, juce::Justification::centredLeft, true);
}

void LibraryPanel::Cats::listBoxItemClicked (int row, const juce::MouseEvent&) { owner.selectCategory (row); }

int LibraryPanel::getNumRows() { return category < (int) std::size (kCategories) ? builtInItems.size() : fileItems.size(); }

void LibraryPanel::paintListBoxItem (int row, juce::Graphics& g, int w, int h, bool selected)
{
    if (selected) { g.setColour (sodium.withAlpha (0.18f)); g.fillRect (0, 0, w, h); }
    juce::String name, where;
    if (category < (int) std::size (kCategories)) { if (row < builtInItems.size()) name = BuiltInLibrary::displayName (builtInItems[row]); where = BETONG_PRODUCT_NAME; }
    else if (row < fileItems.size()) { name = fileItems[row].getFileNameWithoutExtension(); where = fileItems[row].getParentDirectory().getFileName(); }
    g.setColour (selected ? sodium : text);
    g.setFont (juce::FontOptions (12.0f));
    g.drawText (name, 10, 0, w - 150, h, juce::Justification::centredLeft, true);
    g.setColour (muted);
    g.setFont (juce::FontOptions (10.0f));
    g.drawText (where, w - 140, 0, 132, h, juce::Justification::centredRight, true);
}

void LibraryPanel::listBoxItemClicked (int row, const juce::MouseEvent&)
{
    const int pad = proc.selectedPad;
    if (category < (int) std::size (kCategories)) { if (row < builtInItems.size()) proc.loadBuiltInToPad (pad, builtInItems[row]); }
    else if (row < fileItems.size()) proc.loadFileToPad (pad, fileItems[row]);
    proc.triggerPad (pad);
    if (loaded) loaded();
}

void LibraryPanel::paint (juce::Graphics& g)
{
    drawPanel (g, getLocalBounds(), utf8 ("BIBLIOTEK"), utf8 ("Klicka för att ladda till PAD ") + juce::String (proc.selectedPad + 1));
}

void LibraryPanel::resized()
{
    auto r = getLocalBounds().reduced (12, 8);
    r.removeFromTop (22);
    auto top = r.removeFromTop (30);
    closeButton.setBounds (top.removeFromRight (70));
    top.removeFromRight (6);
    addFolder.setBounds (top.removeFromLeft (130));
    top.removeFromLeft (6);
    removeFolder.setBounds (top.removeFromRight (110));
    top.removeFromRight (6);
    folderBox.setBounds (top);
    r.removeFromTop (8);
    catList.setBounds (r.removeFromLeft (190));
    r.removeFromLeft (8);
    itemList.setBounds (r);
}

//==============================================================================
// Sequencer

int StepGrid::stepAt (int x) const { return juce::jlimit (0, kMaxSteps - 1, x * kMaxSteps / juce::jmax (1, getWidth())); }

void StepGrid::paint (juce::Graphics& g)
{
    const auto pat = proc.getPattern();
    const auto& ln = pat.lanes[(size_t) lane];
    const int cur = proc.laneStep[(size_t) lane].load();
    const bool running = proc.hostPlaying.load() || proc.internalPlay.load();
    const auto col = BetongColours::lane (lane);
    const float cw = (float) getWidth() / kMaxSteps;

    // MOTOR och liv: räkna fram samma levande kopia som ljudtråden spelar, och visa skillnaden
    const bool motorOnLane = proc.motorRunning.load() && ! ln.lock;
    const int morphTo = (int) proc.getParam ("morphTo");
    const float morph = morphTo != proc.getScene() ? proc.getParam ("morph") : 0.0f;
    const bool motorLive = (running && (motorOnLane || ln.life > 0)) || morph > 0.001f;
    const auto barNow = (juce::int64) std::floor (proc.motorBar.load());
    Lane evo = ln;
    bool resting = false, listening = false;
    if (motorLive)
    {
        const auto target = morph > 0.001f ? proc.getScenePattern (morphTo).lanes[(size_t) lane] : Lane {};
        makeLive (evo, lane, proc.motorSettings(), motorOnLane && running, barNow, morph > 0.001f ? &target : nullptr, morph);
        if (evo.euclid) applyEuclid (evo);
        resting = motorOnLane && ((proc.motorLaneMask.load() >> lane) & 1) == 0;
    }
    if (running && ln.callResp > 0) listening = callRespSilent (ln, barNow);

    for (int i = 0; i < kMaxSteps; ++i)
    {
        auto r = juce::Rectangle<float> (i * cw, 0, cw, (float) getHeight()).reduced (1.5f, 1.0f);
        const auto& st = ln.steps[(size_t) i];
        if (i >= ln.length)
        {
            g.setColour (line.withAlpha (0.5f));
            g.drawRoundedRectangle (r, 3.0f, 1.0f);
            continue;
        }
        const bool beat = (i % 4) == 0;
        const float alpha = st.ghost ? 0.38f : (st.prob < 100 ? 0.45f + st.prob * 0.004f : 1.0f);
        g.setColour (st.on ? col.withAlpha (alpha) : (beat ? juce::Colour (0xff2a2d30) : raised));
        g.fillRoundedRectangle (r, 3.0f);
        if (st.on && st.accent)
        {
            g.setColour (juce::Colours::white.withAlpha (0.85f));
            g.fillRect (r.withHeight (2.5f).reduced (2.0f, 0.0f));
        }
        if (running && i == cur)
        {
            g.setColour (juce::Colours::white.withAlpha (0.55f));
            g.drawRoundedRectangle (r, 3.0f, 1.5f);
        }
        if (st.on)
        {
            g.setColour (ground);
            g.setFont (juce::FontOptions (9.0f, juce::Font::bold));
            juce::String mark = st.ratchet > 1 ? juce::String::charToString (0xd7) + juce::String ((int) st.ratchet)
                              : st.prob < 100 ? juce::String ((int) st.prob)
                              : st.semi != 0 ? (st.semi > 0 ? "+" : "") + juce::String ((int) st.semi)
                              : juce::String();
            g.setColour (st.ghost ? text : ground);
            g.drawText (mark, r, juce::Justification::centred, false);
            if(st.decayLock || st.driveLock || st.toneLock){
                g.setColour(juce::Colours::white);
                for(int j=0;j<3;++j)if(j==0?st.decayLock:j==1?st.toneLock:st.driveLock)
                    g.fillRect(r.getX()+2+4*j,r.getBottom()-5,3.f,3.f);
            }
            if (st.semi != 0 && (st.ratchet > 1 || st.prob < 100))
            {
                g.setColour (sodium);
                g.fillEllipse (juce::Rectangle<float> (4.0f, 4.0f).withCentre ({ r.getRight() - 4.0f, r.getBottom() - 4.0f }));
            }
        }
        if (motorLive)
        {
            const auto& ev = evo.steps[(size_t) i];
            if (st.on && ! ev.on && (ln.life > 0 || morph > 0.001f) && ! motorOnLane)
            {
                g.setColour (ground.withAlpha (0.6f));
                g.fillRoundedRectangle (r, 3.0f);
            }
            else if (st.on && ! ev.on)
            {
                // motorn har tagit bort slaget: mörkt och överstruket
                g.setColour (ground.withAlpha (0.6f));
                g.fillRoundedRectangle (r, 3.0f);
                g.setColour (cold.withAlpha (0.8f));
                g.drawLine (r.getX() + 3.0f, r.getBottom() - 3.0f, r.getRight() - 3.0f, r.getY() + 3.0f, 1.4f);
            }
            else if (! st.on && ev.on)
            {
                // motorn har lagt till ett slag: kall ram
                g.setColour (cold.withAlpha (ev.ghost ? 0.55f : 0.95f));
                g.drawRoundedRectangle (r.reduced (0.5f), 3.0f, 1.6f);
                g.fillEllipse (juce::Rectangle<float> (4.0f, 4.0f).withCentre (r.getCentre()));
            }
            else if (st.on && (st.accent != ev.accent || st.ghost != ev.ghost || st.ratchet != ev.ratchet
                               || st.semi != ev.semi || st.prob != ev.prob))
            {
                g.setColour (cold);
                g.fillEllipse (juce::Rectangle<float> (5.0f, 5.0f).withCentre ({ r.getRight() - 4.0f, r.getY() + 4.0f }));
            }
        }
    }
    // trig-villkor: liten etikett överst i steget
    for (int i = 0; i < juce::jmin (ln.length, kMaxSteps); ++i)
    {
        const auto& st = ln.steps[(size_t) i];
        if (! st.on || st.cond == CondAlways) continue;
        static const char* shortNames[] = { "", "1:2", "2:2", "1:3", "2:3", "3:3", "1:4", "2:4", "3:4", "4:4", "1:8", "8:8", "F", "!F", "P", "!P" };
        auto r = juce::Rectangle<float> (i * cw, 0, cw, (float) getHeight()).reduced (1.5f, 1.0f);
        g.setColour (ground.withAlpha (0.75f));
        g.fillRect (r.withHeight (9.0f));
        g.setColour (cold);
        g.setFont (juce::FontOptions (7.5f, juce::Font::bold));
        g.drawText (shortNames[st.cond % kNumConds], r.withHeight (9.0f), juce::Justification::centred, false);
    }
    if (resting || listening)
    {
        g.setColour (ground.withAlpha (0.62f));
        g.fillRect (getLocalBounds());
        g.setColour (cold.withAlpha (0.9f));
        g.setFont (juce::FontOptions (10.0f, juce::Font::bold));
        g.drawText (resting ? utf8 ("VILAR · MOTORN") : (ln.callResp == 1 ? utf8 ("LYSSNAR · FRÅGAR SNART") : utf8 ("LYSSNAR · SVARAR SNART")),
                    getLocalBounds().withTrimmedLeft (8), juce::Justification::centredLeft, false);
    }
}

void StepGrid::mouseDown (const juce::MouseEvent& e)
{
    const int s = stepAt (e.x);
    if (e.mods.isPopupMenu()) { showStepMenu (s); return; }
    const auto mods = e.mods;
    proc.editLane (lane, [&] (Lane& l)
    {
        l.euclid = false;
        if (s >= l.length) l.length = s + 1;
        auto& st = l.steps[(size_t) s];
        if (mods.isShiftDown())
        {
            // normal -> stark -> svag -> normal
            if (! st.on) { st.on = true; st.accent = true; st.ghost = false; }
            else if (st.accent) { st.accent = false; st.ghost = true; }
            else if (st.ghost) st.ghost = false;
            else st.accent = true;
            paintValue = true;
        }
        else if (mods.isAltDown()) { st.on = true; st.prob = st.prob == 100 ? 75 : st.prob == 75 ? 50 : st.prob == 50 ? 25 : 100; }
        else if (mods.isCommandDown()) { st.on = true; st.ratchet = (uint8_t) (st.ratchet >= 4 ? 1 : st.ratchet + 1); }
        else { st.on = ! st.on; paintValue = st.on; if (! st.on) { st.accent = false; st.ghost = false; st.prob = 100; st.ratchet = 1; st.semi = 0; } }
    });
    lastPainted = s;
    repaint();
}

void StepGrid::mouseDrag (const juce::MouseEvent& e)
{
    if (e.mods.isPopupMenu() || e.mods.isAnyModifierKeyDown()) return;
    const int s = stepAt (e.x);
    if (s == lastPainted) return;
    lastPainted = s;
    proc.editLane (lane, [&] (Lane& l) { if (s < l.length) { l.euclid = false; l.steps[(size_t) s].on = paintValue; } });
    repaint();
}

void StepGrid::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w)
{
    // rulla över ett tänt steg = ändra tonen en halvton i taget
    wheelAccum += w.deltaY * (w.isReversed ? -1.0f : 1.0f);
    const int dir = wheelAccum > 0.12f ? 1 : wheelAccum < -0.12f ? -1 : 0;
    if (dir == 0) return;
    wheelAccum = 0.0f;
    const int s = stepAt (e.x);
    bool changed = false;
    proc.editLane (lane, [&] (Lane& l)
    {
        auto& st = l.steps[(size_t) s];
        if (s < l.length && st.on) { st.semi = (int8_t) juce::jlimit (-24, 24, st.semi + dir); changed = true; }
    });
    if (changed)
    {
        proc.triggerPadPitched (proc.getPattern().lanes[(size_t) lane].pad, proc.getPattern().lanes[(size_t) lane].steps[(size_t) s].semi);
        repaint();
    }
}

void StepGrid::showStepMenu (int s)
{
    juce::PopupMenu m;
    m.addSectionHeader ("STEG " + juce::String (s + 1));
    m.addItem (1, utf8 ("På / av"));
    juce::PopupMenu lvl;
    lvl.addItem (21, utf8 ("Stark"));
    lvl.addItem (22, utf8 ("Normal"));
    lvl.addItem (23, utf8 ("Svag (ghost)"));
    m.addSubMenu (utf8 ("Styrka"), lvl);
    juce::PopupMenu tone;
    for (int v = 12; v >= -12; --v) tone.addItem (200 + v + 24, (v > 0 ? "+" : "") + juce::String (v) + utf8 (v == 0 ? " (grundton)" : ""));
    m.addSubMenu (utf8 ("Ton"), tone);
    juce::PopupMenu prob;
    for (int v : { 100, 75, 50, 25, 10 }) prob.addItem (100 + v, juce::String (v) + " %");
    m.addSubMenu (utf8 ("Sannolikhet"), prob);
    juce::PopupMenu rat;
    for (int v = 1; v <= 4; ++v) rat.addItem (10 + v, v == 1 ? utf8 ("Ingen") : juce::String::charToString (0xd7) + juce::String (v));
    m.addSubMenu ("Ratchet", rat);
    juce::PopupMenu cond;
    for (int c = 0; c < kNumConds; ++c)
    {
        static const char* help[] = { "", "  (varannat varv, första)", "  (varannat varv, andra)", "", "", "", "  (första av fyra)", "", "", "  (fjärde av fyra)", "", "",
                                      "  (bara när FILL hålls)", "  (inte under FILL)", "  (om förra villkoret slog in)", "  (om förra villkoret inte slog in)" };
        if (c == CondFill) cond.addSeparator();
        cond.addItem (300 + c, utf8 (condName (c)) + utf8 (help[c]));
    }
    m.addSubMenu (utf8 ("Villkor"), cond);
    auto step=proc.getPattern().lanes[(size_t)lane].steps[(size_t)s];
    auto locks=[&](int base,const char* name,int current,juce::StringArray values){
        juce::PopupMenu sub;
        for(int i=0;i<5;++i)sub.addItem(base+i,values[i],true,current==i);
        m.addSubMenu(utf8(name),sub);
    };
    locks(400,"Lås decay",step.decayLock,{"Av","30 ms","80 ms","180 ms","450 ms"});
    locks(410,"Lås tonfilter",step.toneLock,{"Av","400 Hz","1200 Hz","3000 Hz","8000 Hz"});
    locks(420,"Lås drive",step.driveLock,{"Av","+3 dB","+6 dB","+12 dB","+18 dB"});
    m.addSeparator();
    m.addItem (3, utf8 ("Töm spåret"));
    m.addItem (4, utf8 ("Fyll varje steg"));
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withMousePosition(), [this, s] (int r)
    {
        if (r == 0) return;
        proc.editLane (lane, [&] (Lane& l)
        {
            l.euclid = false;
            auto& st = l.steps[(size_t) s];
            if (r == 1) st.on = ! st.on;
            else if (r == 21) { st.on = true; st.accent = true; st.ghost = false; }
            else if (r == 22) { st.on = true; st.accent = false; st.ghost = false; }
            else if (r == 23) { st.on = true; st.accent = false; st.ghost = true; }
            else if (r >= 300 && r < 300 + kNumConds) { st.on = true; st.cond = (uint8_t) (r - 300); }
            else if(r>=400 && r<=424){
                st.on=true;
                if(r<410)st.decayLock=(uint8_t)(r-400);
                else if(r<420)st.toneLock=(uint8_t)(r-410);
                else st.driveLock=(uint8_t)(r-420);
            }
            else if (r >= 212 && r<=236) { st.on = true; st.semi = (int8_t) (r - 200 - 24); }
            else if (r == 3) for (auto& x : l.steps) x = Step {};
            else if (r == 4) for (int i = 0; i < l.length; ++i) l.steps[(size_t) i].on = true;
            else if (r > 100 && r <= 200) { st.on = true; st.prob = (uint8_t) (r - 100); }
            else if (r > 10 && r <= 14) { st.on = true; st.ratchet = (uint8_t) (r - 10); }
        });
        repaint();
    });
}

LaneRow::LaneRow (BetongProcessor& p, int laneIndex, std::function<void (int)> onSelect)
    : grid (p, laneIndex), proc (p), lane (laneIndex), selectLane (std::move (onSelect))
{
    for (int i = 1; i <= kPads; ++i) padBox.addItem ("Pad " + juce::String (i), i);
    for (int i = 0; i < kNumRates; ++i) rateBox.addItem (kRates[i].name, i + 1);
    padBox.setTooltip (utf8 ("Vilken pad spåret spelar"));
    rateBox.setTooltip (utf8 ("Spårets takt. 5-del och 7-del ger skeva polyrytmer"));

    lenSlider.setRange (1, kMaxSteps, 1);
    hitsSlider.setRange (0, kMaxSteps, 1);
    rotSlider.setRange (0, kMaxSteps - 1, 1);
    for (auto* s : { &lenSlider, &hitsSlider, &rotSlider }) { styleIncDec (*s); addAndMakeVisible (*s); }
    lenSlider.setTooltip (utf8 ("Spårets längd i steg"));
    hitsSlider.setTooltip (utf8 ("Euklid: antal slag"));
    rotSlider.setTooltip (utf8 ("Euklid: rotation"));

    lockButton.setButtonText (utf8 ("Lås"));
    for (auto* b : { &euclidButton, &muteButton, &soloButton, &lockButton })
    {
        b->setClickingTogglesState (true);
        addAndMakeVisible (*b);
    }
    muteButton.setColour (juce::TextButton::buttonOnColourId, juce::Colour (0xff6b6f73));
    soloButton.setColour (juce::TextButton::buttonOnColourId, cold);
    euclidButton.setTooltip (utf8 ("Euklidiskt läge: sprider slagen jämnt"));
    lockButton.setTooltip (utf8 ("Lås spåret så att slumpen inte rör det"));
    addAndMakeVisible (padBox);
    addAndMakeVisible (rateBox);
    addAndMakeVisible (grid);

    padBox.onChange = [this] { proc.editLane (lane, [&] (Lane& l) { l.pad = padBox.getSelectedId() - 1; }); repaint(); };
    rateBox.onChange = [this] { proc.editLane (lane, [&] (Lane& l) { l.rate = rateBox.getSelectedId() - 1; }); };
    lenSlider.onValueChange = [this] { proc.editLane (lane, [&] (Lane& l) { l.length = (int) lenSlider.getValue(); }); grid.repaint(); };
    hitsSlider.onValueChange = [this]
    {
        proc.editLane (lane, [&] (Lane& l) { l.hits = (int) hitsSlider.getValue(); });
        grid.repaint();
    };
    rotSlider.onValueChange = [this] { proc.editLane (lane, [&] (Lane& l) { l.rotate = (int) rotSlider.getValue(); }); grid.repaint(); };
    euclidButton.onClick = [this]
    {
        const bool on = euclidButton.getToggleState();
        proc.editLane (lane, [&] (Lane& l)
        {
            l.euclid = on;
            if (on) { int n = 0; for (int i = 0; i < l.length; ++i) n += l.steps[(size_t) i].on ? 1 : 0; l.hits = juce::jmax (1, n); }
        });
        refresh();
    };
    muteButton.onClick = [this] { proc.editLane (lane, [&] (Lane& l) { l.mute = muteButton.getToggleState(); }); };
    soloButton.onClick = [this] { proc.editLane (lane, [&] (Lane& l) { l.solo = soloButton.getToggleState(); }); };
    lockButton.onClick = [this] { proc.editLane (lane, [&] (Lane& l) { l.lock = lockButton.getToggleState(); }); };
    refresh();
}

void LaneRow::refresh()
{
    const auto pat = proc.getPattern();
    const auto& l = pat.lanes[(size_t) lane];
    padBox.setSelectedId (l.pad + 1, juce::dontSendNotification);
    rateBox.setSelectedId (l.rate + 1, juce::dontSendNotification);
    if (! lenSlider.isMouseButtonDown()) lenSlider.setValue (l.length, juce::dontSendNotification);
    if (! hitsSlider.isMouseButtonDown()) hitsSlider.setValue (l.hits, juce::dontSendNotification);
    if (! rotSlider.isMouseButtonDown()) rotSlider.setValue (l.rotate, juce::dontSendNotification);
    euclidButton.setToggleState (l.euclid, juce::dontSendNotification);
    muteButton.setToggleState (l.mute, juce::dontSendNotification);
    soloButton.setToggleState (l.solo, juce::dontSendNotification);
    lockButton.setToggleState (l.lock, juce::dontSendNotification);
    hitsSlider.setEnabled (l.euclid);
    rotSlider.setEnabled (l.euclid);
    repaint();
}

void LaneRow::paint (juce::Graphics& g)
{
    const auto pat = proc.getPattern();
    const auto& l = pat.lanes[(size_t) lane];
    const bool sel = proc.selectedLane == lane;
    if (sel)
    {
        g.setColour (sodium.withAlpha (0.07f));
        g.fillRoundedRectangle (getLocalBounds().toFloat(), 4.0f);
    }
    auto r = labelArea;
    g.setColour (BetongColours::lane (lane));
    g.fillRoundedRectangle (r.removeFromLeft (6).withSizeKeepingCentre (6, 16).toFloat(), 2.0f);
    r.removeFromLeft (6);
    juce::String tag = l.life > 0 ? utf8 ("LIV") : juce::String();
    if (l.callResp > 0) tag << (tag.isEmpty() ? "" : " ") << (l.callResp == 1 ? utf8 ("FRÅGA") : utf8 ("SVAR"));
    if (tag.isNotEmpty())
    {
        g.setColour (cold);
        g.setFont (juce::FontOptions (8.5f, juce::Font::bold));
        g.drawText (tag, r.removeFromBottom (r.getHeight() / 2 + 2).withTrimmedBottom (1), juce::Justification::bottomLeft, true);
    }
    g.setColour (sel ? sodium : text);
    g.setFont (juce::FontOptions (11.0f, juce::Font::bold));
    g.drawText (juce::String (lane + 1) + " " + upper (padName (proc, l.pad)), r, tag.isNotEmpty() ? juce::Justification::bottomLeft : juce::Justification::centredLeft, true);
}

void LaneRow::resized()
{
    if (compact)
    {
        auto r = getLocalBounds().reduced (2, 2);
        auto top = r.removeFromTop (r.getHeight() / 2).reduced (0, 2);
        auto bot = r.reduced (0, 2);
        labelArea = top.removeFromLeft (150);
        auto put = [] (juce::Rectangle<int>& row, juce::Component& c, int w) { c.setBounds (row.removeFromLeft (w)); row.removeFromLeft (6); };
        put (top, padBox, 80); put (top, rateBox, 80); put (top, lenSlider, 70);
        put (bot, euclidButton, 30); put (bot, hitsSlider, 70); put (bot, rotSlider, 70);
        auto right = bot.removeFromRight (3 * 34 + 4);
        muteButton.setBounds (right.removeFromLeft (32)); right.removeFromLeft (2);
        soloButton.setBounds (right.removeFromLeft (32)); right.removeFromLeft (2);
        lockButton.setBounds (right.removeFromLeft (38));
        return;
    }
    auto r = getLocalBounds().reduced (2, 2);
    labelArea = r.removeFromLeft (104);
    auto put = [&] (juce::Component& c, int w) { c.setBounds (r.removeFromLeft (w)); r.removeFromLeft (4); };
    put (padBox, 64);
    put (lenSlider, 52);
    put (rateBox, 62);
    put (euclidButton, 24);
    put (hitsSlider, 52);
    put (rotSlider, 52);
    auto right = r.removeFromRight (3 * 28 + 4);
    muteButton.setBounds (right.removeFromLeft (26)); right.removeFromLeft (2);
    soloButton.setBounds (right.removeFromLeft (26)); right.removeFromLeft (2);
    lockButton.setBounds (right.removeFromLeft (32));
    r.removeFromRight (4);
    grid.setBounds (r);
}

void LaneRow::mouseDown (const juce::MouseEvent& e)
{
    if (! labelArea.contains (e.getPosition())) return;
    if (selectLane) selectLane (lane);
    if (e.mods.isPopupMenu()) showLaneMenu();
}

void LaneRow::showLaneMenu()
{
    const auto l = proc.getPattern().lanes[(size_t) lane];
    juce::PopupMenu m;
    m.addSectionHeader (utf8 ("SPÅR ") + juce::String (lane + 1));
    juce::PopupMenu life;
    for (int k = 0; k < kNumLife; ++k) life.addItem (400 + k, utf8 (lifeName (k)), true, l.life == k);
    m.addSubMenu ("Game of Life", life);
    juce::PopupMenu cr;
    cr.addItem (500, utf8 ("Av"), true, l.callResp == 0);
    cr.addItem (501, utf8 ("Fråga (spelar först)"), true, l.callResp == 1);
    cr.addItem (502, utf8 ("Svar (spelar sedan)"), true, l.callResp == 2);
    cr.addSeparator();
    for (int b : { 1, 2, 4, 8 }) cr.addItem (510 + b, utf8 ("Block om ") + juce::String (b) + (b == 1 ? utf8 (" takt") : utf8 (" takter")), true, l.crBars == b);
    m.addSubMenu (utf8 ("Fråga och svar"), cr);
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withMousePosition(), [this] (int r)
    {
        if (r == 0) return;
        proc.editLane (lane, [&] (Lane& x)
        {
            if (r >= 400 && r < 400 + kNumLife) x.life = r - 400;
            else if (r >= 500 && r <= 502) x.callResp = r - 500;
            else if (r > 510) x.crBars = r - 510;
        });
        refresh();
    });
}

//==============================================================================
// Euklid-fliken

EuclidPanel::EuclidPanel (BetongProcessor& p, std::function<void()> onChange) : proc (p), changed (std::move (onChange))
{
    rotEvery.addItemList ({ "Av", "Varje takt", "Var 2:a takt", "Var 3:e takt", "Var 4:e takt", "Var 5:e takt", "Var 8:e takt", "Var 16:e takt" }, 1);
    breatheBars.addItemList ({ "4 takter", "8 takter", "16 takter", "32 takter" }, 1);
    fillOf.addItem ("Av", 1);
    for (int i = 0; i < kLanes; ++i) fillOf.addItem (utf8 ("Spår ") + juce::String (i + 1), i + 2);
    for (auto* c : { &rotEvery, &breatheBars, &fillOf }) addAndMakeVisible (*c);

    auto setup = [this] (juce::Slider& sl, int lo, int hi, const juce::String& tip)
    {
        sl.setRange (lo, hi, 1);
        styleIncDec (sl);
        sl.setTooltip (tip);
        addAndMakeVisible (sl);
    };
    setup (breathe, 0, 16, utf8 ("Hur många slag antalet sveper upp och ner (euklidiska spår), eller hur mycket tätheten andas"));
    setup (accHits, 0, 32, utf8 ("Accentlager: antal starka slag"));
    setup (accLen, 1, 32, utf8 ("Accentlager: längd i steg. Annan längd än spåret = accenterna vandrar"));
    setup (ratHits, 0, 32, utf8 ("Ratchetlager: antal skurar"));
    setup (ratLen, 1, 32, utf8 ("Ratchetlager: längd i steg"));
    setup (ratCount, 2, 4, utf8 ("Ratchetlager: slag per skur"));
    setup (toneHits, 0, 32, utf8 ("Tonlager: antal tonhopp"));
    setup (toneLen, 1, 32, utf8 ("Tonlager: längd i steg"));
    setup (toneSemi, -24, 24, utf8 ("Tonlager: tonhoppet i halvtoner"));
    clearAll.setTooltip (utf8 ("Stäng av all euklid-magi på spåret"));
    addAndMakeVisible (clearAll);

    rotEvery.onChange = [this] { static const int v[] = { 0, 1, 2, 3, 4, 5, 8, 16 }; const int i = rotEvery.getSelectedItemIndex(); if (i >= 0) edit ([&] (Lane& l) { l.rotEvery = v[i]; }); };
    breatheBars.onChange = [this] { static const int v[] = { 4, 8, 16, 32 }; const int i = breatheBars.getSelectedItemIndex(); if (i >= 0) edit ([&] (Lane& l) { l.breatheBars = v[i]; }); };
    fillOf.onChange = [this] { const int id = fillOf.getSelectedId(); if (id > 0) edit ([&] (Lane& l) { l.fillOf = id - 2; }); };
    breathe.onValueChange = [this] { edit ([&] (Lane& l) { l.breathe = (int) breathe.getValue(); }); };
    accHits.onValueChange = [this] { edit ([&] (Lane& l) { l.accHits = (int) accHits.getValue(); }); };
    accLen.onValueChange = [this] { edit ([&] (Lane& l) { l.accLen = (int) accLen.getValue(); }); };
    ratHits.onValueChange = [this] { edit ([&] (Lane& l) { l.ratHits = (int) ratHits.getValue(); }); };
    ratLen.onValueChange = [this] { edit ([&] (Lane& l) { l.ratLen = (int) ratLen.getValue(); }); };
    ratCount.onValueChange = [this] { edit ([&] (Lane& l) { l.ratCount = (int) ratCount.getValue(); }); };
    toneHits.onValueChange = [this] { edit ([&] (Lane& l) { l.toneHits = (int) toneHits.getValue(); }); };
    toneLen.onValueChange = [this] { edit ([&] (Lane& l) { l.toneLen = (int) toneLen.getValue(); }); };
    toneSemi.onValueChange = [this] { edit ([&] (Lane& l) { l.toneSemi = (int) toneSemi.getValue(); }); };
    clearAll.onClick = [this]
    {
        edit ([] (Lane& l) { l.rotEvery = 0; l.breathe = 0; l.accHits = 0; l.ratHits = 0; l.toneHits = 0; l.fillOf = -1; });
        refresh();
    };
}

void EuclidPanel::edit (std::function<void (Lane&)> fn)
{
    if (updating) return;
    proc.editLane (proc.selectedLane, [&] (Lane& l) { fn (l); });
    if (changed) changed();
}

void EuclidPanel::refresh()
{
    const auto pat = proc.getPattern();
    const auto& l = pat.lanes[(size_t) proc.selectedLane];
    const juce::ScopedValueSetter<bool> svs (updating, true);
    static const int rv[] = { 0, 1, 2, 3, 4, 5, 8, 16 };
    rotEvery.setText (utf8 ("Var ") + juce::String (l.rotEvery) + utf8 (":e takt"), juce::dontSendNotification);
    for (int i = 0; i < 8; ++i) if (rv[i] == l.rotEvery) rotEvery.setSelectedItemIndex (i, juce::dontSendNotification);
    static const int bv[] = { 4, 8, 16, 32 };
    int bi = 2; for (int i = 0; i < 4; ++i) if (bv[i] == l.breatheBars) bi = i;
    breatheBars.setSelectedItemIndex (bi, juce::dontSendNotification);
    fillOf.setSelectedId (l.fillOf + 2, juce::dontSendNotification);
    breathe.setValue (l.breathe, juce::dontSendNotification);
    accHits.setValue (l.accHits, juce::dontSendNotification); accLen.setValue (l.accLen, juce::dontSendNotification);
    ratHits.setValue (l.ratHits, juce::dontSendNotification); ratLen.setValue (l.ratLen, juce::dontSendNotification);
    ratCount.setValue (l.ratCount, juce::dontSendNotification);
    toneHits.setValue (l.toneHits, juce::dontSendNotification); toneLen.setValue (l.toneLen, juce::dontSendNotification);
    toneSemi.setValue (l.toneSemi, juce::dontSendNotification);
    repaint();
}

void EuclidPanel::paint (juce::Graphics& g)
{
    static const char* labels[] = { "ROTERA SJÄLV", "ANDAS (slag · tid)", "ACCENTLAGER (slag/längd)", "RATCHETLAGER (slag/längd/×)",
                                    "TONLAGER (slag/längd/ton)", "FYLL LUCKORNA I", "" };
    for (size_t i = 0; i < rows.size(); ++i)
    {
        if (labels[i][0] == 0) continue;
        g.setColour (muted);
        g.setFont (juce::FontOptions (10.0f, juce::Font::bold));
        g.drawText (utf8 (labels[i]), rows[i].withWidth (170), juce::Justification::centredLeft, true);
    }
}

void EuclidPanel::resized()
{
    auto r = getLocalBounds();
    const int rh = r.getHeight() / (int) rows.size();
    for (auto& row : rows) row = r.removeFromTop (rh);
    auto put = [] (juce::Rectangle<int> row, std::initializer_list<juce::Component*> cs)
    {
        row.removeFromLeft (172);
        const int w = row.getWidth() / (int) cs.size();
        for (auto* c : cs) c->setBounds (row.removeFromLeft (w).reduced (2, 2));
    };
    put (rows[0], { &rotEvery });
    put (rows[1], { &breathe, &breatheBars });
    put (rows[2], { &accHits, &accLen });
    put (rows[3], { &ratHits, &ratLen, &ratCount });
    put (rows[4], { &toneHits, &toneLen, &toneSemi });
    put (rows[5], { &fillOf });
    clearAll.setBounds (rows[6].withSizeKeepingCentre (150, rows[6].getHeight() - 4).withX (rows[6].getRight() - 150));
}

//==============================================================================
// MOTOR-fliken

void EnergyView::paint (juce::Graphics& g)
{
    auto area = getLocalBounds().toFloat();
    g.setColour (raised);
    g.fillRoundedRectangle (area, 5.0f);
    g.setColour (line2);
    g.drawRoundedRectangle (area.reduced (0.5f), 5.0f, 1.0f);

    const auto st = [this] { auto s = proc.motorSettings(); s.on = true; return s; }();
    const bool on = proc.motorSettings().on;
    const bool running = proc.motorRunning.load();
    const double now = proc.motorBar.load();

    // fönstret: hela låten för låtformerna, annars 128 takter runt där vi är
    const int total = motor::formBars (st.form);
    double from = 0.0, span = total > 0 ? (double) total : 128.0;
    if (total == 0 && running) from = juce::jmax (0.0, std::floor ((now - 32.0) / 16.0) * 16.0);

    auto plot = area.reduced (6.0f, 4.0f);
    plot.removeFromTop (14.0f);   // delarnas namn
    plot.removeFromBottom (10.0f); // taktnummer
    auto xOf = [&] (double bar) { return plot.getX() + (float) ((bar - from) / span) * plot.getWidth(); };
    auto yOf = [&] (float e) { return plot.getBottom() - e * plot.getHeight(); };

    // delarna som band med namn
    {
        int sec = -1; double secStart = from;
        int band = 0;
        auto flush = [&] (double endBar)
        {
            if (sec < 0) return;
            const float x0 = xOf (secStart), x1 = xOf (endBar);
            const bool dark = sec == motor::SecBreak || sec == motor::SecLyft;
            g.setColour (dark ? ground.withAlpha (0.55f) : (band % 2 ? line.withAlpha (0.35f) : juce::Colours::transparentBlack));
            g.fillRect (juce::Rectangle<float> (x0, area.getY() + 2.0f, x1 - x0, area.getHeight() - 4.0f));
            if (x1 - x0 > 26.0f)
            {
                g.setColour (muted);
                g.setFont (juce::FontOptions (8.5f, juce::Font::bold));
                g.drawText (utf8 (motor::sectionName (sec)), juce::Rectangle<float> (x0 + 2.0f, area.getY() + 3.0f, x1 - x0 - 4.0f, 11.0f),
                            juce::Justification::centredLeft, true);
            }
            ++band;
        };
        for (double b = from; b < from + span; b += 1.0)
        {
            const int s = motor::locate (st, b + 0.5).section;
            if (s != sec) { flush (b); sec = s; secStart = b; }
        }
        flush (from + span);
    }

    if (mapMode)
    {
        paintMap (g, plot, from, span);
    }
    else
    {
    // energikurvan
    juce::Path curve, fill;
    const int steps = juce::jmax (2, (int) plot.getWidth());
    for (int i = 0; i <= steps; ++i)
    {
        const double b = from + span * i / steps;
        const float x = xOf (b), y = yOf (motor::energyAt (st, b));
        if (i == 0) { curve.startNewSubPath (x, y); fill.startNewSubPath (x, plot.getBottom()); }
        curve.lineTo (x, y);
        fill.lineTo (x, y);
    }
    fill.lineTo (plot.getRight(), plot.getBottom());
    fill.closeSubPath();
    const auto accent = on ? sodium : muted;
    g.setGradientFill (juce::ColourGradient (accent.withAlpha (0.28f), 0.0f, plot.getY(), accent.withAlpha (0.02f), 0.0f, plot.getBottom(), false));
    g.fillPath (fill);
    g.setColour (accent);
    g.strokePath (curve, juce::PathStrokeType (2.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }
    g.setColour (muted);
    g.setFont (juce::FontOptions (8.0f, juce::Font::bold));
    g.drawText (mapMode ? utf8 ("KARTA · klicka för kurvan") : utf8 ("KURVA · klicka för kartan"),
                juce::Rectangle<float> (plot.getRight() - 160.0f, plot.getBottom() + 1.0f, 160.0f, 9.0f), juce::Justification::centredRight, false);

    // taktnummer var 16:e takt
    g.setFont (juce::FontOptions (8.0f));
    g.setColour (muted.withAlpha (0.8f));
    const int tickEvery = span > 160.0 ? 32 : 16;
    for (double b = std::ceil (from / tickEvery) * tickEvery; b < from + span; b += tickEvery)
    {
        const float x = xOf (b);
        g.fillRect (x, plot.getBottom(), 1.0f, 3.0f);
        if (x < plot.getRight() - 150.0f) // plats för etiketten om kurva/karta
        g.drawText (juce::String ((int) b + 1), juce::Rectangle<float> (x + 2.0f, plot.getBottom() + 1.0f, 30.0f, 9.0f), juce::Justification::centredLeft, false);
    }

    // spelhuvudet
    if (running)
    {
        const double pos = total > 0 ? std::fmod (now, (double) total) : now;
        const float x = xOf (pos), y = yOf (proc.motorEnergy.load());
        g.setColour (cold);
        g.fillRect (x - 0.75f, plot.getY(), 1.5f, plot.getHeight());
        g.fillEllipse (juce::Rectangle<float> (7.0f, 7.0f).withCentre ({ x, y }));
    }
    else
    {
        g.setColour (text.withAlpha (on ? 0.75f : 0.9f));
        g.setFont (juce::FontOptions (11.0f, juce::Font::bold));
        g.drawText (on ? utf8 ("Tryck Play så börjar motorn") : utf8 ("Tryck LÅT DEN LEVA så lever beatet av sig självt"),
                    plot.toNearestInt(), juce::Justification::centred, false);
        if (! kIsSmidet)
        {
            g.setColour (text.withAlpha (0.45f));
            g.setFont (juce::FontOptions (10.0f));
            g.drawText (utf8 ("Vill du att hela låten byggs åt dig? Det gör KOLV."), plot.toNearestInt().withTrimmedTop (34),
                        juce::Justification::centred, false);
        }
    }
}

// Utvecklingskartan: en rad per spår, en kolumn per takt. Ljusare = fler slag, mörkt = spåret vilar,
// kall markering = motorn, livet eller morfen har ändrat mönstret i den takten.
void EnergyView::paintMap (juce::Graphics& g, juce::Rectangle<float> plot, double from, double span)
{
    const auto st = proc.motorSettings();
    const auto pat = proc.getPattern();
    const int morphTo = (int) proc.getParam ("morphTo");
    const float morph = morphTo != proc.getScene() ? proc.getParam ("morph") : 0.0f;
    const auto target = morph > 0.001f ? proc.getScenePattern (morphTo) : Pattern {};

    juce::String key;
    key << (int) st.on << st.form << (int) st.seed << st.move << st.depth << st.chaos << morph << morphTo << from << span
        << plot.getWidth() << plot.getHeight();
    for (const auto& l : pat.lanes) key << laneToString (l);
    if (key != mapKey || ! mapImage.isValid())
    {
        mapKey = key;
        const int w = juce::jmax (1, (int) plot.getWidth()), h = juce::jmax (1, (int) plot.getHeight());
        mapImage = juce::Image (juce::Image::ARGB, w, h, true);
        juce::Graphics mg (mapImage);
        const float rowH = (float) h / kLanes;
        const int bars = juce::jmax (1, (int) span);
        const float colW = (float) w / (float) bars;
        for (int li = 0; li < kLanes; ++li)
        {
            Lane base = pat.lanes[(size_t) li];
            if (base.euclid) applyEuclid (base);
            int baseHits = 0;
            for (int i = 0; i < base.length; ++i) baseHits += base.steps[(size_t) i].on ? 1 : 0;
            const auto col = BetongColours::lane (li);
            for (int b = 0; b < bars; ++b)
            {
                const auto bar = (juce::int64) from + b;
                const auto cell = juce::Rectangle<float> (b * colW, li * rowH, juce::jmax (1.0f, colW - (colW > 3.0f ? 1.0f : 0.0f)), rowH - 1.0f);
                if (base.mute || baseHits == 0) continue;
                const bool active = ! st.on || base.lock || motor::laneActive (st, li, base.pad, (double) bar + 0.5);
                if (! active) { mg.setColour (line.withAlpha (0.5f)); mg.fillRect (cell); continue; }
                Lane live = pat.lanes[(size_t) li];
                makeLive (live, li, st, st.on && ! base.lock, bar, morph > 0.001f ? &target.lanes[(size_t) li] : nullptr, morph);
                if (live.euclid) applyEuclid (live);
                int hits = 0; bool changed = false;
                for (int i = 0; i < live.length; ++i)
                {
                    const auto& a = live.steps[(size_t) i];
                    const auto& o = base.steps[(size_t) i];
                    hits += a.on ? 1 : 0;
                    changed |= a.on != o.on || (a.on && (a.accent != o.accent || a.ghost != o.ghost || a.ratchet != o.ratchet || a.semi != o.semi));
                }
                const float v = juce::jlimit (0.0f, 1.0f, (float) hits / (float) juce::jmax (1, baseHits) * 0.6f);
                mg.setColour (col.withAlpha (0.25f + 0.7f * v));
                mg.fillRect (cell);
                if (changed) { mg.setColour (cold); mg.fillRect (cell.withHeight (juce::jmin (2.0f, rowH * 0.25f))); }
            }
        }
    }
    g.drawImage (mapImage, plot);
}

void MidiDragButton::mouseDrag (const juce::MouseEvent& e)
{
    juce::TextButton::mouseDrag (e);
    if (dragging || e.getDistanceFromDragStart() < 6) return;
    dragging = true;
    const auto file = proc.exportMidi (proc.midiExportBars (choice));
    if (file.existsAsFile())
        juce::DragAndDropContainer::performExternalDragDropOfFiles ({ file.getFullPathName() }, false, this, [this] { dragging = false; });
    else
        dragging = false;
}

void MidiDragButton::mouseUp (const juce::MouseEvent& e)
{
    juce::TextButton::mouseUp (e);
    if (! dragging && ! e.mouseWasDraggedSinceMouseDown()) showMenu();
}

void MidiDragButton::showMenu()
{
    juce::PopupMenu m;
    m.addSectionHeader (utf8 ("DRA KNAPPEN TILL DAW:EN"));
    m.addItem (-1, utf8 ("Det som spelas, med motor och liv, blir en MIDI-fil"), false);
    m.addSeparator();
    m.addItem (1000, utf8 ("Hela formen (") + juce::String (proc.midiExportBars (0)) + utf8 (" takter)"), true, choice == 0);
    for (int b : { 8, 16, 32, 64, 128, 256 })
        m.addItem (1000 + b, juce::String (b) + utf8 (" takter"), true, choice == b);
    m.addSeparator();
    m.addItem (1, utf8 ("Spara MIDI-fil..."));
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this), [this] (int r)
    {
        if (r >= 1000) { choice = r - 1000; return; }
        if (r != 1) return;
        const auto file = proc.exportMidi (proc.midiExportBars (choice));
        chooser = std::make_unique<juce::FileChooser> (utf8 ("Spara MIDI"), juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile (file.getFileName()), "*.mid");
        chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles | juce::FileBrowserComponent::warnAboutOverwriting,
                              [file] (const juce::FileChooser& fc)
        {
            auto dest = fc.getResult();
            if (dest == juce::File()) return;
            if (! dest.hasFileExtension ("mid")) dest = dest.withFileExtension ("mid");
            file.copyFileTo (dest);
        });
    });
}

void MotorPanel::showPresetMenu()
{
    juce::PopupMenu m;
    m.addSectionHeader (utf8 ("MOTORLÄGEN"));
    for (int i = 0; i < motor::kNumPresets; ++i)
        m.addItem (i + 1, utf8 (motor::kPresets[i].name) + utf8 ("  ·  ") + utf8 (motor::formName (motor::kPresets[i].form)));
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&presetButton), [this] (int r)
    {
        if (r <= 0) return;
        const auto& pr = motor::kPresets[r - 1];
        proc.setParam ("mForm", (float) pr.form);
        proc.setParam ("mMove", pr.move); proc.setParam ("mDepth", pr.depth); proc.setParam ("mChaos", pr.chaos);
        proc.setParam ("mFilt", pr.filt); proc.setParam ("mDub", pr.dub); proc.setParam ("mPump", pr.pump); proc.setParam ("mFeel", pr.feel);
        proc.setParam ("mOn", 1.0f);
        tick();
    });
}

void MotorPanel::showAiMenu()
{
    juce::PopupMenu m;
    m.addSectionHeader (utf8 ("AI-HJÄLP · UTAN NYCKLAR"));
    m.addItem (1, utf8 ("1. Kopiera AI-fråga"));
    m.addItem (2, utf8 ("2. Klistra in AI-svar"));
    m.addSeparator();
    m.addItem (3, utf8 ("Så funkar det..."));
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&aiButton), [this] (int r)
    {
        if (r == 1)
        {
            juce::SystemClipboard::copyTextToClipboard (proc.aiPrompt());
            juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::InfoIcon, utf8 ("Frågan är kopierad"),
                utf8 ("Klistra in den i valfri AI-chatt (Gemini, ChatGPT, Claude). Skriv din stil, en låt eller en artist överst där det står STIL. "
                      "Kopiera sedan hela svaret och välj Klistra in AI-svar."), {}, this);
        }
        else if (r == 2)
        {
            const auto err = proc.applyAiAnswer (juce::SystemClipboard::getTextFromClipboard());
            if (err.isNotEmpty())
                juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, utf8 ("Det gick inte"), err, {}, this);
            tick();
        }
        else if (r == 3)
        {
            juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::InfoIcon, utf8 ("AI-hjälp utan nycklar"),
                utf8 ("1. Kopiera AI-fråga: BETONG lägger en färdig fråga i urklipp. Den beskriver formatet, ljuden på padarna och mönstret som spelar.\n\n"
                      "2. Klistra in frågan i valfri AI-chatt och skriv vad du vill ha överst: en stil, en känsla, en låt eller en artist.\n\n"
                      "3. Kopiera hela svaret och välj Klistra in AI-svar. Mönstret, swingen och motorn laddas. Låsta spår lämnas i fred, och Ångra backar."), {}, this);
        }
    });
}

MotorPanel::MotorPanel (BetongProcessor& p, std::function<void()> onToggle) : proc (p), energy (p)
{
    auto& s = proc.apvts;
    addAndMakeVisible (energy);
    aiButton.setTooltip (utf8 ("AI-hjälp utan nycklar: kopiera en färdig fråga till valfri AI-chatt och klistra in svaret"));
    aiButton.setColour (juce::TextButton::textColourOffId, cold);
    aiButton.onClick = [this] { showAiMenu(); };
    addAndMakeVisible (aiButton);
    presetButton.setTooltip (utf8 ("Färdiga motorlägen: form och alla sju rattar på en gång"));
    presetButton.onClick = [this] { showPresetMenu(); };
    addAndMakeVisible (presetButton);
    midiButton.setTooltip (utf8 ("Dra till DAW:en: det som spelas, med motor och liv, blir en MIDI-fil. Klicka för längd och spara."));
    midiButton.setColour (juce::TextButton::textColourOffId, cold);
    addAndMakeVisible (midiButton);

    onButton.setClickingTogglesState (true);
    onAtt = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (s, "mOn", onButton);
    onButton.setTooltip (utf8 ("Slå på motorn: spår kommer och går, mönstret ändras lite per fras och filtren andas. Ditt mönster ändras aldrig."));
    onButton.onClick = [cb = std::move (onToggle)] { if (cb) cb(); };
    addAndMakeVisible (onButton);

    for (int i = 0; i < motor::kNumForms; ++i) formBox.addItem (utf8 (motor::formName (i)), i + 1);
    formAtt = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (s, "mForm", formBox);
    formBox.setTooltip (utf8 ("Låtformen. Bara liv: allt spelar, bara små förändringar. Fri: ändlösa vågor med break ibland. "
                              "Kort, Låt och Afterhour: intro, bygg, topp, break, lyft, topp 2 och utrull."));
    addAndMakeVisible (formBox);

    for (int i = 0; i < motor::kNumPlans; ++i) planBox.addItem (utf8 (motor::planName (i)), i + 1);
    planAtt = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (s, "mPlan", planBox);
    planBox.setTooltip (utf8 ("BYGGSÄTT: hur låten byggs. Trappan, Hypnos, Pendel, Falskt slut, Dubtunnel, Hårt direkt, Smyg, Brandvägg eller Kaosstorm. Följ FORM = som förut."));
    planBox.onChange = [this] { status = utf8 (motor::planInfo (planBox.getSelectedItemIndex())); repaint(); };
    addAndMakeVisible (planBox);
    variAtt = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (s, "mVari", variSlider);
    variSlider.setTooltip (utf8 ("VARIATION: hur olika varje varv blir. Längder, ordning, vilka spår som kommer in först, och ibland en helt annan mall för ett varv. 0 = varje varv likadant."));
    for (int i = 0; i < motor::kNumDropp; ++i) droppBox.addItem (utf8 (motor::droppName (i)), i + 1);
    for (int i = 0; i < motor::kNumBreak; ++i) breakBox.addItem (utf8 (motor::breakName (i)), i + 1);
    droppAtt = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (s, "mDropp", droppBox);
    breakAtt = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (s, "mBreak", breakBox);
    droppBox.setTooltip (utf8 ("DROPP: hur droppet förbereds. VIRVEL = virvel som rullar allt tätare, TYST = ett slag tystnad, SVEP = filtret svischar upp, KAST = sista takten kastas i ekot, ALLT = allt på en gång, INGET = rakt in. AUTO = olika varje gång."));
    breakBox.setTooltip (utf8 ("BREAK: vad som är kvar i breaket. ATMOSFÄR = hats och ytor, KICKEN KVAR = kicken driver vidare, BASEN KVAR = bara basen och ytor, TOMT = nästan tyst. AUTO = olika varje gång."));
    addAndMakeVisible (droppBox); addAndMakeVisible (breakBox);

    seedButton.setTooltip (utf8 ("NY seed: en helt ny utveckling av samma mönster. Samma seed låter alltid likadant."));
    seedButton.onClick = [this] { proc.newMotorSeed(); tick(); };
    seedButton.setColour (juce::TextButton::textColourOffId, sodium);
    addAndMakeVisible (seedButton);

    seedLabel.setEditable (false, true, false);
    seedLabel.setJustificationType (juce::Justification::centred);
    seedLabel.setColour (juce::Label::backgroundColourId, raised);
    seedLabel.setColour (juce::Label::outlineColourId, line2);
    seedLabel.setFont (juce::FontOptions (13.0f, juce::Font::bold));
    seedLabel.setTooltip (utf8 ("Seed. Dubbelklicka och skriv ett nummer (1-9999) för att ta fram en utveckling igen."));
    seedLabel.onTextChange = [this]
    {
        const int v = seedLabel.getText().retainCharacters ("0123456789").getIntValue();
        if (v >= 1) proc.setParam ("mSeed", (float) juce::jlimit (1, 9999, v));
        shownSeed = -1;
        tick();
    };
    addAndMakeVisible (seedLabel);

    struct K { Knob* k; const char* id; const char* name; const char* tip; };
    const K knobs[] = {
        { &kMove,  "mMove",  "RÖRELSE", "Hur ofta saker ändras: från var 32:a takt till varannan takt" },
        { &kDepth, "mDepth", "DJUP",    "Hur stora ändringarna blir: ett slag i taget eller flera" },
        { &kChaos, "mChaos", "KAOS",    "Drar i allt på en gång: rörelse, djup, ojämnare energi, fler drops och glitch" },
        { &kFilt,  "mFilt",  "FILTER",  "Andningsfilter, stängning inför skiften, resonanstoppar och master-svep i break och lyft" },
        { &kDub,   "mDub",   "DUB",     "Dub-kast: ett slag kastas in i delayen på slutet av frasen" },
        { &kPump,  "mPump",  "PUMP",    "Sidechain från kicken och drive som växer med energin" },
        { &kFeel,  "mFeel",  "SVÄNG",   "Velocity-vågor, mikrotiming och swing som driver långsamt" },
        { &kVari,  "mVari",  "VARIERA", "VARIATION: hur olika varje varv blir. Längder, ordning, vilka spår som kommer in först, och ibland en helt annan mall för ett varv. 0 = varje varv likadant." },
    };
    for (const auto& k : knobs)
    {
        k.k->attach (s, k.id, utf8 (k.name));
        k.k->slider.setTooltip (utf8 (k.tip));
        addAndMakeVisible (*k.k);
    }
    kFilt.setAccent (cold); kDub.setAccent (cold); kFeel.setAccent (cold); kVari.setAccent (sodium);
    tick();
}

void MotorPanel::tick()
{
    const auto st = proc.motorSettings();
    onButton.setButtonText (st.on ? utf8 ("MOTOR PÅ") : utf8 ("MOTOR AV"));
    if ((int) st.seed != shownSeed && ! seedLabel.isBeingEdited())
    {
        shownSeed = (int) st.seed;
        seedLabel.setText (utf8 ("SEED ") + juce::String (shownSeed).paddedLeft ('0', 4), juce::dontSendNotification);
    }

    juce::String s;
    if (! st.on)
        s = utf8 ("Motorn räknar fram en levande kopia av ditt mönster. Låsta spår lämnas i fred.");
    else if (! proc.motorRunning.load())
        s = utf8 ("Redo. Formen följer låtens position i DAW:en, takt 1 = intro.");
    else
    {
        const double bar = proc.motorBar.load();
        const auto w = motor::locate (st, bar);
        s = utf8 ("Takt ") + juce::String ((int) std::floor (bar) + 1) + utf8 (" · ") + utf8 (motor::sectionName (w.section))
          + utf8 (" · energi ") + juce::String (juce::roundToInt (w.energy * 100.0f)) + " %";
        if (w.toNext < 1.0e6) s += utf8 (" · skifte om ") + juce::String ((int) std::ceil (w.toNext - 1.0e-6)) + utf8 (" takter");
        const int mask = proc.motorLaneMask.load();
        juce::String lanes;
        for (int l = 0; l < kLanes; ++l) if ((mask >> l) & 1) lanes << (l + 1) << " ";
        s += utf8 (" · spelar ") + (lanes.isEmpty() ? utf8 ("inget") : lanes.trim());
    }
    if (s != status) { status = s; repaint (statusArea); }
    energy.repaint();
}

void MotorPanel::paint (juce::Graphics& g)
{
    g.setColour (muted);
    g.setFont (juce::FontOptions (10.0f));
    g.drawFittedText (status, statusArea, juce::Justification::centredLeft, 2, 0.9f);
}

void MotorPanel::resized()
{
    auto r = getLocalBounds();
    auto top = r.removeFromTop (26);
    onButton.setBounds (top.removeFromLeft (98)); top.removeFromLeft (6);
    formBox.setBounds (top.removeFromLeft (118)); top.removeFromLeft (6);
    presetButton.setBounds (top.removeFromLeft (76)); top.removeFromLeft (6);
    seedButton.setBounds (top.removeFromRight (36)); top.removeFromRight (4);
    seedLabel.setBounds (top);
    r.removeFromTop (4);
    {
        auto row = r.removeFromTop (24);
        const int w = (row.getWidth() - 12) / 3;
        planBox.setBounds (row.removeFromLeft (w)); row.removeFromLeft (6);
        droppBox.setBounds (row.removeFromLeft (w)); row.removeFromLeft (6);
        breakBox.setBounds (row);
    }
    r.removeFromTop (4);
    statusArea = r.removeFromBottom (26);
    {
        auto b = statusArea;
        midiButton.setBounds (b.removeFromRight (70).reduced (0, 2)); b.removeFromRight (4);
        aiButton.setBounds (b.removeFromRight (56).reduced (0, 2)); b.removeFromRight (6);
        statusArea = b;
    }
    auto knobs = r.removeFromBottom (72);
    r.removeFromBottom (4);
    energy.setBounds (r);
    const int kw = knobs.getWidth() / 8;
    for (auto* k : { &kMove, &kDepth, &kChaos, &kFilt, &kDub, &kPump, &kFeel, &kVari }) k->setBounds (knobs.removeFromLeft (kw));
}

//==============================================================================
// Ring-vyn

juce::Point<float> RingView::centre() const
{
    const float R = outerRadius();
    return { R + 14.0f, (float) getHeight() * 0.5f };
}
float RingView::outerRadius() const { return (float) getHeight() * 0.5f - 4.0f; }
float RingView::ringRadius (int lane) const
{
    // spår 1 (kicken) ytterst, spår 8 innerst
    const float R = outerRadius(), r0 = R * 0.2f;
    return R - (R - r0) * ((float) lane + 0.5f) / (float) kLanes;
}
int RingView::laneAt (juce::Point<float> p) const
{
    const float d = p.getDistanceFrom (centre());
    int best = -1; float bestD = 1.0e9f;
    for (int l = 0; l < kLanes; ++l)
    {
        const float dd = std::abs (d - ringRadius (l));
        if (dd < bestD) { bestD = dd; best = l; }
    }
    const float band = (outerRadius() * 0.8f) / (float) kLanes;
    return bestD <= band * 0.6f ? best : -1;
}
RingView::LegendRow RingView::legendRow (int lane) const
{
    const float R = outerRadius();
    auto info = getLocalBounds().withTrimmedLeft ((int) (R * 2.0f + 40.0f)).reduced (0, 2);
    const int rh = info.getHeight() / kLanes;
    LegendRow lr;
    lr.row = info.withTop (info.getY() + rh * lane).withHeight (rh);
    lr.narrow = lr.row.getWidth() < 330;
    auto line = lr.narrow ? lr.row.withHeight (rh / 2) : lr.row;
    line = line.withSizeKeepingCentre (line.getWidth(), 18);
    lr.load = line.removeFromRight (22); line.removeFromRight (3);
    lr.solo = line.removeFromRight (20); line.removeFromRight (3);
    lr.mute = line.removeFromRight (20);
    return lr;
}

int RingView::legendRowAt (juce::Point<float> p) const
{
    for (int l = 0; l < kLanes; ++l)
        if (legendRow (l).row.toFloat().contains (p)) return l;
    return -1;
}

bool RingView::audible (const betong::Pattern& pat, int lane) const
{
    bool anySolo = false;
    for (auto& l : pat.lanes) anySolo = anySolo || l.solo;
    const auto& l = pat.lanes[(size_t) lane];
    return ! l.mute && (! anySolo || l.solo);
}

juce::String RingView::getTooltip()
{
    const auto p = getMouseXYRelative().toFloat();
    for (int l = 0; l < kLanes; ++l)
    {
        const auto lr = legendRow (l);
        if (lr.mute.toFloat().contains (p)) return "Mute spår " + juce::String (l + 1);
        if (lr.solo.toFloat().contains (p)) return "Solo spår " + juce::String (l + 1);
        if (lr.load.toFloat().contains (p)) return utf8 ("Ladda egen sampling till spår ") + juce::String (l + 1) + utf8 (" (eller dra in en fil)");
    }
    if (laneOrRowAt (p) >= 0) return utf8 ("Högerklick = mute, solo och ljud · dra in en fil för att byta ljud");
    return {};
}

void RingView::filesDropped (const juce::StringArray& files, int x, int y)
{
    const int target = laneOrRowAt ({ (float) x, (float) y });
    int lane = target >= 0 ? target : proc.selectedLane;
    const int first = lane;
    dropLane = -1;
    const auto pat = proc.getPattern();
    for (auto& f : files)
    {
        if (lane >= kLanes) break;
        const int pad = pat.lanes[(size_t) lane].pad;
        if (proc.loadFileToPad (pad, juce::File (f))) ++lane;
    }
    proc.triggerPad (pat.lanes[(size_t) first].pad);
    if (selectLane) selectLane (first);
    if (changed) changed();
    repaint();
}

float RingView::angleOf (juce::Point<float> p) const
{
    const auto c = centre();
    return std::atan2 (p.y - c.y, p.x - c.x);
}

void RingView::paint (juce::Graphics& g)
{
    const auto pat = proc.getPattern();
    const auto c = centre();
    const float R = outerRadius();
    const float band = (R * 0.8f) / (float) kLanes;
    const bool running = proc.hostPlaying.load() || proc.internalPlay.load();

    g.setColour (juce::Colour (0xff141516));
    g.fillEllipse (juce::Rectangle<float> (R * 2.0f + 8.0f, R * 2.0f + 8.0f).withCentre (c));

    for (int l = 0; l < kLanes; ++l)
    {
        const auto& ln = pat.lanes[(size_t) l];
        const float r = ringRadius (l);
        const bool on = audible (pat, l);
        const auto col = on ? BetongColours::lane (l) : BetongColours::lane (l).withSaturation (0.15f).withAlpha (0.35f);
        const bool sel = proc.selectedLane == l;
        g.setColour (sel ? col.withAlpha (0.35f) : line);
        g.drawEllipse (juce::Rectangle<float> (r * 2.0f, r * 2.0f).withCentre (c), sel ? 2.0f : 1.0f);

        const int len = juce::jlimit (1, kMaxSteps, ln.length);
        const float dot = juce::jmin (band * 0.42f, juce::MathConstants<float>::twoPi * r / (float) len * 0.36f);
        const int cur = proc.laneStep[(size_t) l].load();
        for (int i = 0; i < len; ++i)
        {
            const float a = -juce::MathConstants<float>::halfPi + juce::MathConstants<float>::twoPi * (float) i / (float) len;
            const juce::Point<float> p (c.x + r * std::cos (a), c.y + r * std::sin (a));
            const auto& st = ln.steps[(size_t) i];
            if (st.on)
            {
                const float s = dot * (st.accent ? 2.2f : st.ghost ? 1.3f : 1.8f);
                g.setColour (col.withMultipliedAlpha (st.ghost ? 0.5f : 1.0f));
                g.fillEllipse (juce::Rectangle<float> (s, s).withCentre (p));
                if (st.accent) { g.setColour (juce::Colours::white.withAlpha (0.8f)); g.drawEllipse (juce::Rectangle<float> (s, s).withCentre (p), 1.2f); }
            }
            else
            {
                g.setColour (juce::Colour (0xff3a3e42));
                g.fillEllipse (juce::Rectangle<float> (dot * 0.7f, dot * 0.7f).withCentre (p));
            }
            if (running && i == cur)
            {
                g.setColour (juce::Colours::white.withAlpha (0.9f));
                g.drawEllipse (juce::Rectangle<float> (dot * 2.8f, dot * 2.8f).withCentre (p), 1.5f);
            }
        }
    }

    // förklaring till höger: ett spår per rad med dess euklid-magi
    for (int l = 0; l < kLanes; ++l)
    {
        const auto lr = legendRow (l);
        auto row = lr.row;
        const auto& ln = pat.lanes[(size_t) l];
        const bool live = audible (pat, l);
        if (dropLane == l)
        {
            g.setColour (sodium.withAlpha (0.18f));
            g.fillRoundedRectangle (row.toFloat(), 4.0f);
        }
        auto badge = [&] (juce::Rectangle<int> b, const juce::String& t, bool active, juce::Colour onCol)
        {
            g.setColour (active ? onCol : juce::Colour (0xff2a2d30));
            g.fillRoundedRectangle (b.toFloat(), 3.0f);
            g.setColour (active ? juce::Colours::white : muted);
            g.setFont (juce::FontOptions (11.0f, juce::Font::bold));
            g.drawText (t, b, juce::Justification::centred, false);
        };
        badge (lr.mute, "M", ln.mute, juce::Colour (0xff8a8f94));
        badge (lr.solo, "S", ln.solo, cold.darker (0.2f));
        badge (lr.load, "+", false, sodium);
        if (! lr.narrow) row.setRight (lr.mute.getX() - 6);
        int on = 0; for (int i = 0; i < ln.length; ++i) on += ln.steps[(size_t) i].on ? 1 : 0;
        g.setColour (BetongColours::lane (l));
        g.fillRoundedRectangle (row.removeFromLeft (6).withSizeKeepingCentre (6, 14).toFloat(), 2.0f);
        row.removeFromLeft (8);
        auto info0 = proc.getPad (ln.pad);
        g.setColour (proc.selectedLane == l ? sodium : live ? text : muted.withAlpha (0.6f));
        g.setFont (juce::FontOptions (12.0f, juce::Font::bold));
        const bool narrow = lr.narrow;   // smal förklaring (SMIDET): namn på första raden, resten under
        auto nameArea = narrow ? row.removeFromTop (row.getHeight() / 2) : row.removeFromLeft (juce::jmin (190, row.getWidth() / 2));
        if (narrow) nameArea.setRight (lr.mute.getX() - 4);
        g.drawText (juce::String (l + 1) + " " + (info0.sample ? info0.sample->name : utf8 ("Tom")), nameArea, juce::Justification::centredLeft, true);
        juce::String d = juce::String (on) + "/" + juce::String (ln.length) + "  " + kRates[juce::jlimit (0, kNumRates - 1, ln.rate)].name;
        if (ln.euclid) d += "  E rot " + juce::String (ln.rotate);
        juce::StringArray magic;
        if (ln.rotEvery > 0) magic.add (utf8 ("roterar var ") + juce::String (ln.rotEvery));
        if (ln.breathe > 0) magic.add (utf8 ("andas ±") + juce::String (ln.breathe));
        if (ln.accHits > 0) magic.add ("acc " + juce::String (ln.accHits) + "/" + juce::String (ln.accLen));
        if (ln.ratHits > 0) magic.add ("rat " + juce::String (ln.ratHits) + "/" + juce::String (ln.ratLen));
        if (ln.toneHits > 0) magic.add ("ton " + juce::String (ln.toneHits) + "/" + juce::String (ln.toneLen));
        if (ln.fillOf >= 0) magic.add (utf8 ("fyller luckor i ") + juce::String (ln.fillOf + 1));
        g.setColour (muted);
        g.setFont (juce::FontOptions (11.0f));
        if (narrow)
        {
            auto sub = row.withTrimmedBottom (row.getHeight() / 3);
            g.drawText (d, sub.removeFromTop (sub.getHeight() / 2 + 2), juce::Justification::centredLeft, true);
            g.setColour (cold);
            g.drawText (magic.joinIntoString (" · "), row.withTrimmedTop (row.getHeight() / 2 - 2), juce::Justification::centredLeft, true);
        }
        else
        {
            g.drawText (d, row.removeFromLeft (150), juce::Justification::centredLeft, true);
            g.setColour (cold);
            g.drawText (magic.joinIntoString (" · "), row, juce::Justification::centredLeft, true);
        }
    }
    g.setColour (muted);
    g.setFont (juce::FontOptions (10.0f));
    if (getWidth() - (int) (R * 2.0f + 40.0f) >= 330)
        g.drawText (utf8 ("Dra runt = rotera · dra upp/ner eller rulla = antal slag · dubbelklick = euklid på/av"),
                    getLocalBounds().removeFromBottom (14).withTrimmedLeft ((int) (R * 2.0f + 40.0f)), juce::Justification::centredLeft, true);
}

void RingView::mouseDown (const juce::MouseEvent& e)
{
    dragLane = -1;
    for (int l = 0; l < kLanes; ++l)
    {
        const auto lr = legendRow (l);
        if (! lr.row.toFloat().contains (e.position)) continue;
        if (lr.mute.toFloat().contains (e.position)) proc.editLane (l, [] (Lane& ln) { ln.mute = ! ln.mute; });
        else if (lr.solo.toFloat().contains (e.position)) proc.editLane (l, [] (Lane& ln) { ln.solo = ! ln.solo; });
        else if (lr.load.toFloat().contains (e.position)) { if (selectLane) selectLane (l); if (onLoadFile) onLoadFile (l); return; }
        else
        {
            if (selectLane) selectLane (l);
            if (e.mods.isPopupMenu() && onLaneMenu) onLaneMenu (l);
            repaint();
            return;
        }
        if (changed) changed();
        repaint();
        return;
    }
    const int hit = laneAt (e.position);
    if (hit >= 0 && e.mods.isPopupMenu())
    {
        if (selectLane) selectLane (hit);
        if (onLaneMenu) onLaneMenu (hit);
        return;
    }
    dragLane = hit;
    if (dragLane < 0) return;
    if (selectLane) selectLane (dragLane);
    const auto pat = proc.getPattern();
    const auto& ln = pat.lanes[(size_t) dragLane];
    startAngle = angleOf (e.position);
    startY = e.position.y;
    startRotate = ln.rotate;
    startSteps = ln.steps;
    int on = 0; for (int i = 0; i < ln.length; ++i) on += ln.steps[(size_t) i].on ? 1 : 0;
    startHits = ln.euclid ? ln.hits : on;
    lastStepDelta = 0;
    repaint();
}

void RingView::mouseDrag (const juce::MouseEvent& e)
{
    if (dragLane < 0) return;
    const auto pat = proc.getPattern();
    const auto& ln = pat.lanes[(size_t) dragLane];
    const int len = juce::jlimit (1, kMaxSteps, ln.length);

    if (std::abs (e.position.y - startY) > 24.0f && std::abs (e.getDistanceFromDragStartX()) < 12)
    {
        // dra rakt upp/ner = antal slag
        const int target = juce::jlimit (0, len, startHits + (int) ((startY - e.position.y) / 14.0f));
        proc.editLane (dragLane, [&] (Lane& l) { l.euclid = true; l.hits = target; });
    }
    else
    {
        float da = angleOf (e.position) - startAngle;
        while (da > juce::MathConstants<float>::pi) da -= juce::MathConstants<float>::twoPi;
        while (da < -juce::MathConstants<float>::pi) da += juce::MathConstants<float>::twoPi;
        const int delta = juce::roundToInt (da / (juce::MathConstants<float>::twoPi / (float) len));
        if (delta == lastStepDelta) return;
        lastStepDelta = delta;
        proc.editLane (dragLane, [&] (Lane& l)
        {
            if (l.euclid) l.rotate = ((startRotate + delta) % len + len) % len;
            else for (int i = 0; i < len; ++i) l.steps[(size_t) ((i + delta) % len + len) % len] = startSteps[(size_t) i];
        });
    }
    if (changed) changed();
    repaint();
}

void RingView::changeHits (int lane, int delta)
{
    proc.editLane (lane, [&] (Lane& l)
    {
        int on = 0; for (int i = 0; i < l.length; ++i) on += l.steps[(size_t) i].on ? 1 : 0;
        const int base = l.euclid ? l.hits : on;
        l.euclid = true;
        l.hits = juce::jlimit (0, l.length, base + delta);
    });
    if (changed) changed();
    repaint();
}

void RingView::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w)
{
    const int lane = laneAt (e.position);
    if (lane < 0) return;
    wheelAccum += w.deltaY * (w.isReversed ? -1.0f : 1.0f);
    const int dir = wheelAccum > 0.12f ? 1 : wheelAccum < -0.12f ? -1 : 0;
    if (dir == 0) return;
    wheelAccum = 0.0f;
    if (selectLane) selectLane (lane);
    changeHits (lane, dir);
}

void RingView::mouseDoubleClick (const juce::MouseEvent& e)
{
    if (legendRowAt (e.position) >= 0) return;
    const int lane = laneAt (e.position);
    if (lane < 0) return;
    proc.editLane (lane, [&] (Lane& l)
    {
        if (! l.euclid) { int on = 0; for (int i = 0; i < l.length; ++i) on += l.steps[(size_t) i].on ? 1 : 0; l.hits = juce::jmax (1, on); }
        l.euclid = ! l.euclid;
    });
    if (changed) changed();
    repaint();
}

//==============================================================================
// Huvudvyn

BetongContent::BetongContent (BetongProcessor& p)
    : proc (p), wave (p), pads (p, [this] { selectionChanged(); }), library (p, [this] { selectionChanged(); })
{
    setLookAndFeel (&lnf);
    auto& s = proc.apvts;

    // header
    // presets i genremappar (undermenyer), i den ordning grupperna står i Presets.h
    auto fillGrouped = [] (juce::ComboBox& box, auto& table, int count)
    {
        juce::StringArray groups;
        for (int i = 0; i < count; ++i)
            groups.addIfNotAlreadyThere (utf8 (table[i].group != nullptr ? table[i].group : "Övrigt"));
        for (const auto& g : groups)
        {
            juce::PopupMenu sub;
            for (int i = 0; i < count; ++i)
                if (utf8 (table[i].group != nullptr ? table[i].group : "Övrigt") == g)
                    sub.addItem (i + 1, utf8 (table[i].name));
            box.getRootMenu()->addSubMenu (g, sub);
        }
    };
    fillGrouped (kitBox, kKits, kNumKits);
    fillGrouped (patternBox, kPatterns, kNumPatterns);
    fillGrouped (fxBox, kFx, kNumFx);
    kitBox.onChange = [this] { if (kitBox.getSelectedId() > 0) { proc.applyKit (kitBox.getSelectedId() - 1); selectionChanged(); } };
    patternBox.onChange = [this] { if (patternBox.getSelectedId() > 0) { proc.applyPattern (patternBox.getSelectedId() - 1); selectionChanged(); } };
    fxBox.onChange = [this] { if (fxBox.getSelectedId() > 0) { proc.applyFx (fxBox.getSelectedId() - 1); selectionChanged(); } };
    for (auto* c : { &kitBox, &patternBox, &fxBox }) addAndMakeVisible (*c);

    diceKit.onClick = [this] { proc.randomKit(); selectionChanged(); };
    diceFx.onClick = [this] { proc.randomFx(); selectionChanged(); };
    dicePattern.onClick = [this] { proc.randomPattern(); selectionChanged(); };
    diceAll.onClick = [this] { proc.randomAll(); selectionChanged(); };
    undoButton.onClick = [this] { proc.undoRandom(); selectionChanged(); };

    // FRIKTION
    {
        struct KD { Knob* k; const char* id; const char* name; juce::Colour col; const char* tip; };
        const KD kd[] = {
            { &kPocket, "pocket", "POCKET", sodium, "Grundsläpet: hur sent allt utom kicken landar bakom rutnätet, 0-45 ms. Kicken är ankaret och står still. Varje spår har en egen faktor (SLÄP SPÅR i spårpanelen)." },
            { &kTroghet, "troghet", "TRÖGHET", sodium, "Slag i rad släpar mer och mer: +8, +18, +30 ms, som genom sirap, och släpper vid nästa paus. Ratchets släpar också." },
            { &kHuman, "humanize", "HUMANIZE", concrete, "± upp till 3 ms analogt fladder per slag. Samma varje varv, så det andas men brusar inte." },
            { &kInterlock, "interlock", "INTERLOCK", cold, "Spåren lyssnar på varandra: clap/rim före perc före hats. Upp till 50 %: krockande slag duckas i volym och svans. Över 50 %: det svagare slaget flyttas 1/32 eller 1/64 bakåt som ett spökslag, så trummorna svarar varandra." },
            { &kMRatchet, "mratchet", "MIKRO-RATCHET", cold, "Chans att ett slag studsar 2-3 gånger, snabbare och svagare, som en repig nål eller en sen kvintol. Aldrig på taktslagen." },
            { &kVDecay, "vdecay", "VEL → DECAY", concrete, "Spökslag och sena slag blir kortare och mörkare, accenter öppnar sin svans." },
            { &kGlue, "tapeglue", "TAPE GLUE", juce::Colour (0xffffb066), "Kicken trycker ner svansarna från resten (pump) och allt går genom en varm, asymmetrisk bandmättnad. Maskinen andas i baktakt." },
        };
        for (auto& k : kd)
        {
            k.k->attach (s, k.id, utf8 (k.name));
            k.k->setAccent (k.col);
            k.k->slider.setTooltip (utf8 (k.tip));
            addAndMakeVisible (*k.k);
        }
        pocketDice.setTooltip (utf8 ("Slumpar nytt släp, tröghet, interlock och tejp, egna släp-faktorer per spår och nya polyrytmiska längder (11, 13, 15, 16). Alltid något som svänger. Ångra tar tillbaka."));
        pocketDice.onClick = [this] { proc.dicePocket(); selectionChanged(); };
        polyButton.setTooltip (utf8 ("Ger trumspåren egna längder efter roll: kick 16, hats 15, clap/rim 13, perc 11 och 13. Spåren glider isär och möts igen först efter hundratals takter. Låsta spår rörs inte. Ångra tar tillbaka."));
        polyButton.onClick = [this] { proc.polyLengths(); selectionChanged(); };
        weave = std::make_unique<WeaveView> (proc);
        gridButton.setClickingTogglesState (true);
        gridButton.setTooltip (utf8 ("GRID PÅ: allt slår rakt på rutnätet. Inget släp, ingen tröghet, humanize, mikrotiming eller drivande swing. Bara SWING-ratten svänger. Bra när du vill ha det helt tajt."));
        gridAtt = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (s, "grid", gridButton);
        for (auto* c : std::initializer_list<juce::Component*> { &pocketDice, &polyButton, &gridButton, weave.get() }) addAndMakeVisible (*c);
    }
    for (auto* b : std::initializer_list<juce::Component*> { &diceKit, &diceFx, &dicePattern, &diceAll, &undoButton }) addAndMakeVisible (*b);
    diceKit.setTooltip (utf8 ("Slumpa ljud till alla olåsta pads"));
    diceFx.setTooltip (utf8 ("Slumpa effekter"));
    dicePattern.setTooltip (utf8 ("Slumpa ett nytt skevt mönster"));
    diceAll.setTooltip (utf8 ("Slumpa allt. Galenskap styr hur vilt"));

    playButton.setClickingTogglesState (true);
    playButton.setButtonText (utf8 ("SPELA"));
    playButton.setTooltip (utf8 ("Spela mönstret utan att starta DAW:en"));
    playButton.onClick = [this] { proc.internalPlay.store (playButton.getToggleState()); };
    addAndMakeVisible (playButton);

    crazyKnob.attach (s, "crazy", "GALENSKAP");
    swingKnob.attach (s, "swing", "SWING");
    bpmKnob.attach (s, "bpm", "TEMPO");
    bpmKnob.setAccent (cold);
    for (auto* k : { &crazyKnob, &swingKnob, &bpmKnob }) addAndMakeVisible (*k);

    // vågform, pads, bibliotek
    addAndMakeVisible (wave);
    addAndMakeVisible (pads);
    chopMode.addItemList (kChopModes, 1);
    chopMode.setSelectedId (1, juce::dontSendNotification);
    sensitivity.setSliderStyle (juce::Slider::LinearBar);
    sensitivity.setRange (0.0, 1.0, 0.01);
    sensitivity.setValue (0.6, juce::dontSendNotification);
    sensitivity.setTextValueSuffix (utf8 (" känslighet"));
    sensitivity.setNumDecimalPlacesToDisplay (2);
    sensitivity.setColour (juce::Slider::trackColourId, sodium.withAlpha (0.35f));
    loadButton.onClick = [this] { openFileForSelectedPad(); };
    libButton.onClick = [this] { library.setVisible (! library.isVisible()); library.refresh(); };
    chopButton.onClick = [this]
    {
        const int mode = chopMode.getSelectedId() == 2 ? 8 : chopMode.getSelectedId() == 3 ? 16 : 0;
        proc.chopToPads (proc.selectedPad, mode, (float) sensitivity.getValue());
        proc.selectedPad = 0;
        selectionChanged();
    };
    chopButton.setColour (juce::TextButton::textColourOffId, sodium);
    // BETONG 3: SLÄPP IN
    slappButton.setButtonText (utf8 ("SLÄPP IN"));
    slappButton.setColour (juce::TextButton::buttonColourId, sodium.withAlpha (0.85f));
    slappButton.setColour (juce::TextButton::textColourOffId, juce::Colours::black);
    slappButton.setTooltip (utf8 ("Välj en trumloop. BETONG hittar kick, clap, hats och perc, gör ett kit av de renaste slagen "
                                  "och ett mönster av var de landar. Loopens släp och swing följer med. Hela loopen ligger på pad 16 och spår 8 (tystat). Ångra tar tillbaka."));
    slappButton.onClick = [this] { slappFromFile(); };
    for (auto* c : std::initializer_list<juce::Component*> { &loadButton, &libButton, &chopButton, &chopMode, &sensitivity, &slappButton }) addAndMakeVisible (*c);
    addChildComponent (library);

    // sidopanel
    filterType.addItemList ({ "LP 24", "LP 12", "HP", "BP", "Notch", "Av" }, 1);
    addAndMakeVisible (filterType);
    for (auto* k : { &kCut, &kRes, &kDrive, &kEnv, &kDec, &kCrush, &kSendA, &kSendB, &kVol, &kPan, &kLaneSwing, &kPitch, &kDecay, &kPadVol, &kPadPan }) addAndMakeVisible (*k);
    kLaneSwing.setAccent (cold);
    kLaneDrag.setAccent (sodium);
    kLaneDrag.slider.setTooltip (utf8 ("Spårets egen släp-faktor gånger POCKET. Kicken släpar aldrig."));
    addAndMakeVisible (kLaneDrag);
    revButton.setClickingTogglesState (true);
    addAndMakeVisible (revButton);
    kEnv.setAccent (cold); kDec.setAccent (cold);
    kSendA.setAccent (cold); kSendB.setAccent (cold);

    // sequencer
    for (int l = 0; l < kLanes; ++l)
    {
        rows.push_back (std::make_unique<LaneRow> (proc, l, [this] (int ln) { selectLane (ln); }));
        addAndMakeVisible (*rows.back());
    }
    for (int i = 0; i < kScenes; ++i)
    {
        auto& b = sceneButtons[(size_t) i];
        b.setButtonText (juce::String::charToString ((juce::juce_wchar) ('A' + i)));
        b.setTooltip (utf8 ("Scen ") + b.getButtonText() + utf8 (": byter på nästa takt när det spelar"));
        b.onClick = [this, i] { proc.queueScene (i); selectionChanged(); };
        addAndMakeVisible (b);
    }
    copyScene.setTooltip (utf8 ("Kopiera scenen du ser till en annan scen"));
    copyScene.onClick = [this]
    {
        juce::PopupMenu m;
        for (int i = 0; i < kScenes; ++i)
            if (i != proc.getScene()) m.addItem (i + 1, utf8 ("Kopiera till scen ") + juce::String::charToString ((juce::juce_wchar) ('A' + i)));
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&copyScene), [this] (int r) { if (r > 0) proc.copySceneTo (r - 1); });
    };
    addAndMakeVisible (copyScene);
    kodButton.setButtonText (utf8 ("KOD"));
    kodButton.setTooltip (utf8 ("BETONG-KOD: hela beatet som en kort text. Kopiera och klistra in i en kommentar, så kan andra ladda just ditt beat."));
    kodButton.setColour (juce::TextButton::textColourOffId, sodium);
    kodButton.onClick = [this]
    {
        juce::PopupMenu m;
        m.addItem (1, utf8 ("Kopiera BETONG-kod"));
        m.addItem (2, utf8 ("Klistra in BETONG-kod"));
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&kodButton), [this] (int r)
        {
            auto flash = [this] (const juce::String& t)
            {
                kodButton.setButtonText (t);
                juce::Component::SafePointer<juce::TextButton> b (&kodButton);
                juce::Timer::callAfterDelay (1800, [b] { if (b != nullptr) b->setButtonText (utf8 ("KOD")); });
            };
            if (r == 1) { juce::SystemClipboard::copyTextToClipboard (proc.betongKod()); flash (utf8 ("KOPIERAD")); }
            if (r == 2)
            {
                const auto svar = proc.laddaKod (juce::SystemClipboard::getTextFromClipboard());
                if (svar.startsWith (juce::String::fromUTF8 ("Koden är laddad"))) { flash (utf8 ("LADDAD")); selectionChanged(); repaint(); }
                else juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, "BETONG", utf8 (svar.toRawUTF8()));
            }
        });
    };
    addAndMakeVisible (kodButton);
    fillButton.setTooltip (utf8 ("Håll inne: trumvirvel på clap, snare och toms, dubbla slag på resten"));
    fillButton.setColour (juce::TextButton::textColourOffId, sodium);
    fillButton.onStateChange = [this] { proc.fillHeld.store (fillButton.isDown()); };
    addAndMakeVisible (fillButton);
    svajAtt = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (proc.apvts, "svaj", svajSlider);
    glitchAtt = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (proc.apvts, "glitch", glitchSlider);
    svajSlider.setTooltip (utf8 ("Svaj: slagen släpar lite, styrkan varierar och tonen glider. Mönstret ändras inte."));
    glitchSlider.setTooltip (utf8 ("Glitch: slumpvisa skurar, baklängesslag, tonhopp och tappade slag. Mönstret ändras inte."));
    densAtt = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (proc.apvts, "dens", densSlider);
    densSlider.setTooltip (utf8 ("Densitet: vrid upp för fler slag, ner för glesare. Euklidiska spår lägger till och tar bort slag jämnt fördelat."));
    densSlider.setDoubleClickReturnValue (true, 0.0);
    for (auto* b : { &svajSlider, &glitchSlider, &densSlider })
    {
        b->setColour (juce::Slider::trackColourId, cold.withAlpha (0.45f));
        b->setColour (juce::Slider::textBoxTextColourId, text);
        b->setColour (juce::Slider::backgroundColourId, raised);
        b->setColour (juce::Slider::textBoxOutlineColourId, line2);
        addAndMakeVisible (*b);
    }

    // euklid-flik och ring-vy
    euclidPanel = std::make_unique<EuclidPanel> (proc, [this] { for (auto& r : rows) r->refresh(); if (ringView) ringView->repaint(); });
    addChildComponent (*euclidPanel);
    ringView = std::make_unique<RingView> (proc, [this] (int ln) { selectLane (ln); }, [this] { for (auto& r : rows) r->refresh(); if (euclidPanel) euclidPanel->refresh(); });
    addChildComponent (*ringView);
    ringView->onLoadFile = [this] (int l) { loadFileForLane (l); };
    ringView->onLaneMenu = [this] (int l) { showLaneMenu (l); };
    motorPanel = std::make_unique<MotorPanel> (proc, [this] { for (auto& r : rows) r->grid.repaint(); });
    addChildComponent (*motorPanel);
    for (auto* b : { &tabFilter, &tabEuclid, &tabMotor, &ringButton })
    {
        b->setClickingTogglesState (false);
        addAndMakeVisible (*b);
    }
    tabFilter.setToggleState (true, juce::dontSendNotification);
    tabFilter.onClick = [this] { setSidePage (PageFilter); };
    tabEuclid.onClick = [this] { setSidePage (PageEuclid); };
    tabMotor.onClick = [this] { setSidePage (PageMotor); };
    tabMotor.setTooltip (utf8 ("MOTOR: energikurva, låtform och rattarna som får beatet att leva"));
    tabMotor.setColour (juce::TextButton::buttonOnColourId, cold);
    motorButton.setClickingTogglesState (true);
    motorAtt = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (proc.apvts, "mOn", motorButton);
    motorButton.setButtonText (utf8 ("LÅT DEN LEVA"));
    motorButton.setColour (juce::TextButton::buttonOnColourId, sodium);
    motorButton.setColour (juce::TextButton::textColourOnId, juce::Colour (0xff141414));
    motorButton.setColour (juce::TextButton::textColourOffId, sodium);
    motorButton.setTooltip (utf8 ("LÅT DEN LEVA: motorn tar över. Spår kommer och går, fills, filter och dub-kast, och beatet utvecklas av sig självt. Ditt mönster ändras aldrig."));
    motorButton.onClick = [this] { if (motorButton.getToggleState()) setSidePage (PageMotor); };
    addAndMakeVisible (motorButton);
    breedButton.setTooltip (utf8 ("Avla: para scenen som spelar med en annan scen. Barnet får drag från båda och hamnar i en tredje scen."));
    breedButton.setColour (juce::TextButton::textColourOffId, sodium);
    breedButton.onClick = [this] { showBreedMenu(); };
    addAndMakeVisible (breedButton);
    morphAtt = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (proc.apvts, "morph", morphSlider);
    morphSlider.setTooltip (utf8 ("Morf: stegen glider över mot en annan scen, steg för steg. Högerklick väljer scen. Automatisera den i DAW:en för långa övergångar."));
    morphSlider.setDoubleClickReturnValue (true, 0.0);
    morphSlider.onRightClick = [this] { showMorphMenu(); };
    morphSlider.setColour (juce::Slider::trackColourId, cold.withAlpha (0.45f));
    morphSlider.setColour (juce::Slider::textBoxTextColourId, text);
    morphSlider.setColour (juce::Slider::backgroundColourId, raised);
    morphSlider.setColour (juce::Slider::textBoxOutlineColourId, line2);
    addAndMakeVisible (morphSlider);
    tabEuclid.setTooltip (utf8 ("Euklid-magi för valt spår: rotation som rör sig, andning, lager och fyll luckorna"));
    ringButton.setTooltip (utf8 ("Visa spåren som euklidiska ringar"));
    ringButton.onClick = [this] { setRingMode (! ringView->isVisible()); };
    ringButton.setColour (juce::TextButton::buttonOnColourId, cold);

    // effekter
    delayTime.addItemList ({ "1/8", "1/8 punkt", "3/16", "1/8T", "5/16", "1/4" }, 1);
    stutLen.addItemList ({ "1/4", "1/8", "1/16", "1/32" }, 1);
    delayTimeAtt = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (s, "dTime", delayTime);
    stutLenAtt = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (s, "stutLen", stutLen);
    freezeButton.setClickingTogglesState (true);
    freezeAtt = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (s, "dFreeze", freezeButton);
    freezeButton.setColour (juce::TextButton::buttonOnColourId, cold);
    stutterButton.setColour (juce::TextButton::textColourOffId, sodium);
    stutterButton.onStateChange = [this]
    {
        const bool down = stutterButton.isDown();
        if (auto* prm = proc.apvts.getParameter ("stutter"))
            if ((prm->getValue() > 0.5f) != down) prm->setValueNotifyingHost (down ? 1.0f : 0.0f);
    };
    for (auto* c : std::initializer_list<juce::Component*> { &delayTime, &stutLen, &freezeButton, &stutterButton }) addAndMakeVisible (*c);

    // MIDI IN: sekvensern av, padsen spelas från DAW:en, GLAPP eller KOLV
    midiInButton.setButtonText (utf8 ("MIDI IN"));
    midiInButton.setClickingTogglesState (true);
    midiInButton.setTooltip (utf8 ("På: BETONGS egen sekvenser är av. Padsen spelas bara av MIDI från Bitwig, GLAPP eller KOLV."));
    midiInButton.setColour (juce::TextButton::buttonOnColourId, sodium);
    midiInAtt = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (proc.apvts, "seqMode", midiInButton);
    if (auto* prm = dynamic_cast<juce::AudioParameterChoice*> (proc.apvts.getParameter ("midiMap")))
        midiMapBox.addItemList (prm->choices, 1);
    midiMapBox.setTooltip (utf8 ("Vilka toner som spelar vilken pad. BETONG: C1 = pad 1. GM-trummor: vanliga trumnoter, till exempel från KOLV med KANALER = GM."));
    midiMapAtt = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (proc.apvts, "midiMap", midiMapBox);
    addAndMakeVisible (midiInButton);
    addAndMakeVisible (midiMapBox);
    // MIDI UT: sekvenserns slag ut till DAW:en, ett spår per kanal eller som BETONG-karta
    if (auto* prm = dynamic_cast<juce::AudioParameterChoice*> (proc.apvts.getParameter ("midiOut")))
        midiOutBox.addItemList (prm->choices, 1);
    midiOutBox.setTooltip (utf8 ("MIDI UT: sekvenserns slag skickas ut som noter. Spår → kanal 1-8: varje spår på egen kanal, så du kan spela in dem på egna spår eller styra andra syntar. Bas, stab och lead får riktiga toner (F2 = grundton). BETONG-karta: C1 = pad 1 på kanal 1."));
    midiOutAtt = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (proc.apvts, "midiOut", midiOutBox);
    addAndMakeVisible (midiOutBox);
    kDFb.attach (s, "dFb", utf8 ("ÅTERKOPPL.")); kDTone.attach (s, "dTone", "TON"); kDWob.attach (s, "dWob", "WOBBLE"); kDRet.attach (s, "dRet", utf8 ("NIVÅ"));
    kRSize.attach (s, "rSize", "STORLEK"); kRDrive.attach (s, "rDrive", "DRIVE"); kRCut.attach (s, "rCut", "CUTOFF");
    kRDuck.attach (s, "rDuck", "DUCK"); kRRet.attach (s, "rRet", utf8 ("NIVÅ"));
    kSweep.attach (s, "sweep", "SVEP"); kMCrush.attach (s, "mcrush", "GRUS"); kClip.attach (s, "clip", "CLIPPER"); kOut.attach (s, "out", "UT");
    for (auto* k : { &kDFb, &kDTone, &kDWob, &kDRet, &kRSize, &kRDrive, &kRCut, &kRDuck, &kRRet, &kSweep, &kMCrush, &kClip, &kOut }) addAndMakeVisible (*k);
    kDFb.setAccent (cold); kDTone.setAccent (cold); kDWob.setAccent (cold); kDRet.setAccent (cold);

    if (kIsSmidet)
    {
        // SMIDET: ringarna är maskinen. Inget vågformsfönster, inga pads; spåret redigeras i smedjepanelen.
        kHammer.attach (s, "hammer", "HAMMARE");
        kGlow.attach (s, "glow", utf8 ("GLÖD"));
        kGlow.setAccent (juce::Colour (0xffffb347));
        kHammer.slider.setTooltip (utf8 ("Hammare: tätare, hårdare och fler skurar på en gång"));
        kGlow.slider.setTooltip (utf8 ("Glöd: resonans, drive och mer rumble"));
        soundButton.setTooltip (utf8 ("Välj ljud för det valda spåret"));
        soundButton.onClick = [this] { showLaneSoundMenu(); };
        soundButton.setColour (juce::TextButton::textColourOffId, sodium);
        loadOwnButton.setButtonText (utf8 ("Ladda egen sampling..."));
        loadOwnButton.setTooltip (utf8 ("Ladda en egen ljudfil till det valda spåret. Du kan också dra in filer på ringarna."));
        loadOwnButton.onClick = [this] { loadFileForLane (proc.selectedLane); };
        for (auto* c : std::initializer_list<juce::Component*> { &kHammer, &kGlow, &soundButton, &loadOwnButton }) addAndMakeVisible (*c);
        for (auto* c : std::initializer_list<juce::Component*> { &wave, &pads, &loadButton, &libButton, &chopButton, &chopMode, &sensitivity, &ringButton })
            c->setVisible (false);
        for (auto& r : rows) r->setCompact (true);
        motorButton.setVisible (false); // smedjans huvudrad är full; motorn nås via fliken
        breedButton.setVisible (false);
        morphSlider.setVisible (false);
        setSidePage (PageEuclid);
        setRingMode (true);
    }

    // nedre delens flikar
    {
        const char* names[7] = { "FRIKTION", "EFFEKTER", "SPELA", "LEVANDE", "HYBRID", "PERFORMANCE", "TID" };
        for (int i = 0; i < kLowTabs; ++i)
        {
            auto& b = lowTab[i];
            b.setButtonText (utf8 (names[i]));
            b.setClickingTogglesState (false);
            b.onClick = [this, i] { setLowPage (i); };
            addAndMakeVisible (b);
        }
        lowTab[0].setTooltip (utf8 ("FRIKTION: var slagen landar bakom rutnätet"));
        lowTab[1].setTooltip (utf8 ("EFFEKTER: dub-delay, rumble och master"));
        lowTab[2].setTooltip (utf8 ("SPELA: MIDI in och ut, stutter, play och internt tempo"));
        lowTab[3].setTooltip (utf8 ("LEVANDE: LIV och UTBROTT, FÅNGA och NAV"));
        lowTab[3].setColour (juce::TextButton::buttonOnColourId, cold);

        kLiv.attach (s, "liv", utf8 ("LIV"));
        kLiv.setAccent (sodium);
        kLiv.slider.setTooltip (utf8 ("Spårens filter, drive och dub-sändning vandrar själva inom ramar. Nytt läge varje takt, i en loop på 8 takter som byts var 32:a. 0 = som förut."));
        kUtbrott.attach (s, "utbrott", utf8 ("UTBROTT"));
        kUtbrott.setAccent (cold);
        kUtbrott.slider.setTooltip (utf8 ("Korta händelser i takt: dubkast, filterdyk, stutterskur och rumsvall. Samma ställe i loopen varje varv. 0 = som förut."));
        fangaButton.setButtonText (utf8 ("FÅNGA"));
        fangaButton.setColour (juce::TextButton::buttonColourId, sodium.withAlpha (0.3f));
        fangaButton.setTooltip (utf8 ("FÅNGA: de senaste takterna av det som spelas blir ett eget kit. Ljudet sparas som WAV i Musik/MASKINHALLEN/BETONG FÅNGAT och hackas ut på padsen."));
        fangaButton.onClick = [this]
        {
            const int bars = fangaLen.getSelectedId() == 1 ? 1 : (fangaLen.getSelectedId() == 3 ? 4 : 2);
            const int mode = chopMode.getSelectedId() == 2 ? 8 : chopMode.getSelectedId() == 3 ? 16 : 0;
            const int n = proc.fanga (bars, mode, (float) sensitivity.getValue());
            fangaMsg = n > 0 ? utf8 ("Fångat: ") + juce::String (n) + utf8 (" ljud på padsen") : utf8 ("Spela först: tryck play och låt det gå några takter");
            proc.selectedPad = 0;
            selectionChanged();
            repaint (lowArea);
        };
        fangaLen.addItem (utf8 ("1 TAKT"), 1); fangaLen.addItem (utf8 ("2 TAKTER"), 2); fangaLen.addItem (utf8 ("4 TAKTER"), 3);
        fangaLen.setSelectedId (2, juce::dontSendNotification);
        fangaLen.setTooltip (utf8 ("Hur mycket som fångas"));
        navButton.setButtonText ("NAV");
        navButton.setClickingTogglesState (true);
        navButton.setColour (juce::TextButton::buttonOnColourId, cold);
        navButton.setTooltip (utf8 ("NAV: BETONG skickar sitt gung och sin kick till GRUND, GLAPP och KOLV, så att maskinerna svänger ihop. De lyssnar när de får sin NAV-mottagare."));
        navAtt = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (s, "nav", navButton);
        for (auto* c : std::initializer_list<juce::Component*> { &kLiv, &kUtbrott, &fangaButton, &fangaLen, &navButton }) addAndMakeVisible (*c);
       #if BETONG_XL
        lowTab[4].setTooltip (utf8 ("HYBRID: en syntröst på varje pad. BLEND glider från sampel till synt."));
        lowTab[4].setColour (juce::TextButton::buttonOnColourId, sodium);
        for (int e = 0; e < betong::xl::kNumEngines; ++e) engBox.addItem (utf8 (betong::xl::engineName (e)), e + 1);
        engBox.setTooltip (utf8 ("SYNTMOTOR: vilken syntröst padden har. Tjugo motorer: 808- och 909-kickar, hats, clap, knack, FM-klocka, chip och mer."));
        kBlend.setAccent (sodium);
        kBlend.slider.setTooltip (utf8 ("BLEND: 0 = bara sampel (som BETONG), 100 % = bara synt. Mitt emellan spelar båda lika starkt."));
        kTon.slider.setTooltip (utf8 ("TON: syntens tonhöjd, ±12 halvtoner. Padens PITCH flyttar både sampel och synt."));
        kKar.slider.setTooltip (utf8 ("KARAKTÄR: olika per motor. Kick: drive och tonfall. Hats: brus. Clap: spridning. Knack: trä till metall. FM-klocka: ratio. Chip: färre bitar."));
        kLen.slider.setTooltip (utf8 ("LÄNGD: hur länge synten klingar. Mitten = motorns egen längd."));
        for (auto [i, n] : { std::pair<int, const char*> { 1, "KLASSISK" }, { 2, "FAS-WARP" }, { 3, "KLONARE" }, { 4, "KORN" } }) smodeBox.addItem (utf8 (n), i);
        smodeBox.setTooltip (utf8 ("SAMPELLÄGE: KLASSISK spelar samplet rakt. FAS-WARP låter läshuvudet svaja i ljudfrekvens (metalliskt grus). KLONARE upprepar början 2-8 gånger innan resten spelar. KORN sträcker ut ljudet med korn utan att ändra tonhöjden."));
        kSDjup.setAccent (cold);
        kSDjup.slider.setTooltip (utf8 ("DJUP: FAS-WARP hur mycket det svajar, KLONARE hur många kloner, KORN hur utsträckt och spritt."));
        kSStorl.setAccent (cold);
        kSStorl.slider.setTooltip (utf8 ("STORLEK: FAS-WARP från ljust gnissel till låg vobbel, KLONARE klonens längd, KORN kornens längd."));
        hybridDice.setTooltip (utf8 ("Slumpa syntrösten på vald pad: motor efter padens roll, blend, ton och karaktär."));
        hybridDiceAll.setTooltip (utf8 ("Slumpa syntrösterna på alla 16 pads. Ångra finns uppe till höger."));
        hybridDice.onClick = [this] { proc.randomHybrid (proc.selectedPad); proc.triggerPad (proc.selectedPad); };
        hybridDiceAll.onClick = [this] { proc.randomHybridAll(); selectionChanged(); };
        synthOnly.setTooltip (utf8 ("Blend 100 %: padden spelar bara synten"));
        sampleOnly.setTooltip (utf8 ("Blend 0: padden spelar bara samplet, som i BETONG"));
        synthOnly.onClick = [this] { proc.setParam (BetongProcessor::padId (proc.selectedPad, "blend"), 1.0f); proc.triggerPad (proc.selectedPad); };
        sampleOnly.onClick = [this] { proc.setParam (BetongProcessor::padId (proc.selectedPad, "blend"), 0.0f); proc.triggerPad (proc.selectedPad); };
        for (auto* c : std::initializer_list<juce::Component*> { &kBlend, &kTon, &kKar, &kLen, &engBox, &hybridDice, &hybridDiceAll, &synthOnly, &sampleOnly, &smodeBox, &kSDjup, &kSStorl })
            addChildComponent (*c);

        // PERFORMANCE: håll för att rulla ett spår, loopa sekvensern, och fyra mangel-knappar att hålla
        lowTab[5].setTooltip (utf8 ("PERFORMANCE: rulla spår, loopa och mangla live. Gjort för DJ-set och liveframträdanden."));
        lowTab[5].setColour (juce::TextButton::buttonOnColourId, cold);
        for (int i = 0; i < kLanes; ++i)
        {
            auto& b = rollButtons[(size_t) i];
            b.setColour (juce::TextButton::buttonOnColourId, sodium);
            b.setTooltip (utf8 ("Håll: spåret rullar i vald takt i stället för sitt mönster"));
            b.onStateChange = [this, i]
            {
                const bool down = rollButtons[(size_t) i].isDown();
                const int bit = 1 << i;
                if (down) proc.perfRoll.fetch_or (bit); else proc.perfRoll.fetch_and (~bit);
                rollButtons[(size_t) i].setToggleState (down, juce::dontSendNotification);
            };
        }
        for (auto [id, n] : { std::pair<int, const char*> { 1, "1/8" }, { 2, "1/16" }, { 3, "1/32" }, { 4, "1/16T" } }) rollRate.addItem (n, id);
        rollRate.setSelectedId (2, juce::dontSendNotification);
        rollRate.onChange = [this] { proc.perfRate.store (rollRate.getSelectedId() - 1); };
        rollRate.setTooltip (utf8 ("Hur tätt rullningen slår"));
        rampSlider.setSliderStyle (juce::Slider::LinearHorizontal);
        rampSlider.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
        rampSlider.setRange (-1.0, 1.0, 0.01);
        rampSlider.setValue (0.0, juce::dontSendNotification);
        rampSlider.setDoubleClickReturnValue (true, 0.0);
        rampSlider.setColour (juce::Slider::thumbColourId, sodium);
        rampSlider.setColour (juce::Slider::trackColourId, line);
        rampSlider.onValueChange = [this] { proc.perfRamp.store ((float) rampSlider.getValue()); repaint (perfRollArea); };
        rampSlider.setTooltip (utf8 ("RAMP: åt vänster tonar rullningen ut, åt höger växer den. Mitten = jämn styrka."));
        static const char* loopNames[3] = { "1 SLAG", "2 SLAG", "1 TAKT" };
        static const int loopLens[3] = { 1, 2, 4 };
        for (int i = 0; i < 3; ++i)
        {
            auto& b = loopButtons[(size_t) i];
            b.setButtonText (utf8 (loopNames[i]));
            b.setColour (juce::TextButton::buttonOnColourId, cold);
            b.setTooltip (utf8 ("LOOPA: sekvensern upprepar de senaste slagen. Tryck igen för att släppa; låten fortsätter där den skulle ha varit."));
            b.onClick = [this, i]
            {
                const int len = loopLens[i];
                const bool on = proc.perfLoop.load() != len;
                proc.perfLoop.store (on ? len : 0);
                for (int k = 0; k < 3; ++k) loopButtons[(size_t) k].setToggleState (on && k == i, juce::dontSendNotification);
            };
        }
        static const char* holdNames[4] = { "DYK", "BROMS", "SYNT", "SAMPEL" };
        static const char* holdTips[4] = { "Håll: master-filtret dyker under ett taktslag. Släpp: tillbaka.",
                                           "Håll: bandstopp, hela mixen saktar in och stannar. Släpp: tillbaka direkt.",
                                           "Håll: alla pads spelar bara syntrösten",
                                           "Håll: alla pads spelar bara samplet" };
        static const int holdBits[4] = { BetongProcessor::HoldDyk, BetongProcessor::HoldBroms, BetongProcessor::HoldSynt, BetongProcessor::HoldSampel };
        for (int i = 0; i < 4; ++i)
        {
            auto& b = holdButtons[(size_t) i];
            b.setButtonText (utf8 (holdNames[i]));
            b.setColour (juce::TextButton::buttonOnColourId, i < 2 ? sodium : cold);
            b.setTooltip (utf8 (holdTips[i]));
            b.onStateChange = [this, i]
            {
                const bool down = holdButtons[(size_t) i].isDown();
                const int bit = holdBits[i];
                if (down) proc.perfHold.fetch_or (bit); else proc.perfHold.fetch_and (~bit);
                holdButtons[(size_t) i].setToggleState (down, juce::dontSendNotification);
            };
        }
        for (auto* c : perfComponents()) addChildComponent (*c);

        // TID: egen längd på varje 16-del + KRYP
        lowTab[6].setTooltip (utf8 ("TID: egen längd på varje 16-del och KRYP. Samma motor som KUGGE."));
        lowTab[6].setColour (juce::TextButton::buttonOnColourId, sodium);
        tidRemsa = std::make_unique<TidRemsa> (proc);
        tidRemsa->setTooltip (utf8 ("TID: dra staplarna upp för en längre 16-del, ner för en kortare. Takten håller ändå sin längd, bara gunget inuti ändras. Dubbelklick = rak."));
        tidPaBtn.setClickingTogglesState (true);
        tidPaBtn.setColour (juce::TextButton::buttonOnColourId, sodiumDk);
        tidPaBtn.setTooltip (utf8 ("TID PÅ/AV: av = alla 16-delar lika långa."));
        tidPaAtt = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (proc.apvts, "tidpa", tidPaBtn);
        tidSlump.setTooltip (utf8 ("SLUMP: de flesta 16-delar raka, några korta eller långa. Ettan i takten rörs aldrig."));
        tidSlump.onClick = [this] { proc.slumpaTid(); tidRemsa->repaint(); };
        tidRak.setTooltip (utf8 ("RAKT: alla 16-delar lika långa igen."));
        tidRak.onClick = [this] { proc.rakTid(); tidRemsa->repaint(); };
        kKryp.attach (proc.apvts, "kryp", "KRYP");
        kKryp.setAccent (cold);
        kKryp.slider.setTooltip (utf8 ("KRYP: TID och spårens timing kryper långsamt över takterna, som slitna potentiometrar. Aldrig kicken, inte i GRID. HEM börjar om från noll."));
        krypHem.setTooltip (utf8 ("HEM: allt som krupit går tillbaka och börjar krypa om från den här takten."));
        krypHem.onClick = [this] { proc.krypHem(); };
        for (auto* c : tidComponents()) addChildComponent (*c);

        egnaUtBtn.setClickingTogglesState (true);
        egnaUtBtn.setColour (juce::TextButton::buttonOnColourId, sodiumDk);
        egnaUtBtn.setTooltip (utf8 ("EGNA UTGÅNGAR: på = varje spår går till sin egen stereobuss (Spår 1–8) i DAW:n i stället för huvudutgången. Av = allt i huvudutgången."));
        egnaUtAtt = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (proc.apvts, "egnaut", egnaUtBtn);
        addChildComponent (egnaUtBtn);
       #endif
        if (! kIsSmidet) setLowPage (0);
    }

    setSize (W, H);
    selectionChanged();
    addChildComponent (about);
    startTimerHz (30);
}

BetongContent::~BetongContent()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

void BetongContent::slappFromFile()
{
    chooser = std::make_unique<juce::FileChooser> (utf8 ("Välj en trumloop"), juce::File(), BetongProcessor::audioWildcard);
    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles, [this] (const juce::FileChooser& fc)
    {
        if (! fc.getResult().existsAsFile()) return;
        proc.slappInFile (fc.getResult());
        proc.selectedPad = 0; proc.selectedLane = 0;
        selectionChanged();
        repaint();
    });
}

void BetongContent::openFileForSelectedPad()
{
    chooser = std::make_unique<juce::FileChooser> (utf8 ("Välj ett ljud"), juce::File(), BetongProcessor::audioWildcard);
    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles, [this] (const juce::FileChooser& fc)
    {
        if (fc.getResult().existsAsFile() && proc.loadFileToPad (proc.selectedPad, fc.getResult()))
            proc.triggerPad (proc.selectedPad);
        selectionChanged();
    });
}

void BetongContent::showBreedMenu()
{
    const int cur = proc.getScene();
    auto name = [] (int s) { return juce::String::charToString ((juce::juce_wchar) ('A' + s)); };
    juce::PopupMenu m;
    m.addSectionHeader (utf8 ("AVLA SCEN ") + name (cur) + utf8 (" MED ..."));
    for (int partner = 0; partner < kScenes; ++partner)
    {
        if (partner == cur) continue;
        juce::PopupMenu sub;
        for (int target = 0; target < kScenes; ++target)
            if (target != cur)
                sub.addItem (1 + partner * 10 + target, utf8 ("Barnet hamnar i scen ") + name (target)
                                                       + (target == partner ? utf8 (" (ersätter partnern)") : juce::String()));
        m.addSubMenu (utf8 ("Scen ") + name (partner), sub);
    }
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&breedButton), [this] (int r)
    {
        if (r <= 0) return;
        proc.breedScenes ((r - 1) / 10, (r - 1) % 10);
        selectionChanged();
    });
}

void BetongContent::showMorphMenu()
{
    juce::PopupMenu m;
    m.addSectionHeader (utf8 ("MORFA MOT SCEN"));
    const int to = (int) proc.getParam ("morphTo");
    for (int i = 0; i < kScenes; ++i)
        m.addItem (i + 1, utf8 ("Scen ") + juce::String::charToString ((juce::juce_wchar) ('A' + i)), i != proc.getScene(), i == to);
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&morphSlider), [this] (int r)
    {
        if (r > 0) proc.setParam ("morphTo", (float) (r - 1));
    });
}

#if BETONG_XL
std::vector<juce::Component*> BetongContent::perfComponents()
{
    std::vector<juce::Component*> v;
    for (auto& b : rollButtons) v.push_back (&b);
    for (auto& b : loopButtons) v.push_back (&b);
    for (auto& b : holdButtons) v.push_back (&b);
    v.push_back (&rollRate); v.push_back (&rampSlider);
    return v;
}
std::vector<juce::Component*> BetongContent::tidComponents()
{
    return { tidRemsa.get(), &tidPaBtn, &tidSlump, &tidRak, &kKryp, &krypHem };
}
#endif

void BetongContent::setLowPage (int page)
{
    lowPage = page;
    for (int i = 0; i < kLowTabs; ++i) lowTab[i].setToggleState (i == page, juce::dontSendNotification);
   #if BETONG_XL
    for (auto* c : std::initializer_list<juce::Component*> { &kBlend, &kTon, &kKar, &kLen, &engBox, &hybridDice, &hybridDiceAll, &synthOnly, &sampleOnly, &smodeBox, &kSDjup, &kSStorl })
        c->setVisible (page == 4);
    for (auto* c : perfComponents()) c->setVisible (page == 5);
    for (auto* c : tidComponents()) c->setVisible (page == 6);
   #endif
    for (auto* c : std::initializer_list<juce::Component*> { &kLiv, &kUtbrott, &fangaButton, &fangaLen, &navButton }) c->setVisible (page == 3);
    std::initializer_list<juce::Component*> fric { &pocketDice, &polyButton, &gridButton, &kPocket, &kTroghet, &kHuman, &kInterlock, &kMRatchet, &kVDecay, &kGlue };
    std::initializer_list<juce::Component*> fx { &delayTime, &freezeButton, &kDFb, &kDTone, &kDWob, &kDRet, &kRSize, &kRDrive, &kRCut, &kRDuck, &kRRet,
                                                 &kSweep, &kMCrush, &kClip, &kOut };
    std::initializer_list<juce::Component*> play { &midiInButton, &midiMapBox, &midiOutBox, &bpmKnob, &playButton, &stutLen, &stutterButton };
    for (auto* c : fric) c->setVisible (page == 0);
    if (weave) weave->setVisible (page == 0);
    for (auto* c : fx) c->setVisible (page == 1);
    for (auto* c : play) c->setVisible (page == 2);
   #if BETONG_XL
    egnaUtBtn.setVisible (page == 2);
   #endif
    repaint (lowArea);
}

void BetongContent::setSidePage (int page)
{
    sidePage = page;
    const bool euclid = page == PageEuclid, motorPage = page == PageMotor, filter = page == PageFilter;
    tabFilter.setToggleState (filter, juce::dontSendNotification);
    tabEuclid.setToggleState (euclid, juce::dontSendNotification);
    tabMotor.setToggleState (motorPage, juce::dontSendNotification);
    for (auto* c : std::initializer_list<juce::Component*> { &filterType, &kCut, &kRes, &kDrive, &kEnv, &kDec, &kCrush, &kSendA, &kSendB, &kVol, &kPan, &kLaneSwing, &kLaneDrag })
        c->setVisible (filter);
    // motorfliken tar hela sidopanelen, padens rattar göms så länge (BETONG)
    for (auto* c : std::initializer_list<juce::Component*> { &kPitch, &kDecay, &kPadVol, &kPadPan, &revButton })
        c->setVisible (! motorPage);
    euclidPanel->setVisible (euclid);
    motorPanel->setVisible (motorPage);
    if (euclid) euclidPanel->refresh();
    if (motorPage) motorPanel->tick();
    repaint (sideArea);
}

void BetongContent::setRingMode (bool on)
{
    ringView->setVisible (on);
    ringButton.setToggleState (on, juce::dontSendNotification);
    for (auto& r : rows) r->setVisible (! on);
    repaint (seqArea);
}

void BetongContent::selectLane (int lane)
{
    proc.selectedLane = lane;
    proc.selectedPad = proc.getPattern().lanes[(size_t) lane].pad;
    selectionChanged();
}

void BetongContent::selectionChanged()
{
    auto& s = proc.apvts;
    const int l = proc.selectedLane, p = proc.selectedPad;
    if (l != shownLane)
    {
        shownLane = l;
        filterTypeAtt.reset();
        filterTypeAtt = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (s, BetongProcessor::laneId (l, "type"), filterType);
        kCut.attach (s, BetongProcessor::laneId (l, "cut"), "CUTOFF");
        kRes.attach (s, BetongProcessor::laneId (l, "res"), "RESONANS");
        kDrive.attach (s, BetongProcessor::laneId (l, "drive"), "DRIVE");
        kEnv.attach (s, BetongProcessor::laneId (l, "env"), "ENVELOPE");
        kDec.attach (s, BetongProcessor::laneId (l, "dec"), "DECAY");
        kCrush.attach (s, BetongProcessor::laneId (l, "crush"), "CRUSH");
        kSendA.attach (s, BetongProcessor::laneId (l, "sendA"), utf8 ("SÄND DELAY"));
        kSendB.attach (s, BetongProcessor::laneId (l, "sendB"), utf8 ("SÄND RUMBLE"));
        kVol.attach (s, BetongProcessor::laneId (l, "vol"), "VOLYM");
        kPan.attach (s, BetongProcessor::laneId (l, "pan"), "PANORERING");
        kLaneSwing.attach (s, BetongProcessor::laneId (l, "swing"), utf8 ("SWING SPÅR"));
        kLaneDrag.attach (s, BetongProcessor::laneId (l, "drag"), utf8 ("SLÄP SPÅR"));
    }
    if (p != shownPad)
    {
        shownPad = p;
        kPitch.attach (s, BetongProcessor::padId (p, "pitch"), "PITCH");
        kDecay.attach (s, BetongProcessor::padId (p, "decay"), "DECAY");
        kPadVol.attach (s, BetongProcessor::padId (p, "vol"), "PAD VOLYM");
        kPadPan.attach (s, BetongProcessor::padId (p, "pan"), "PAD PAN");
        revAtt.reset();
        revAtt = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (s, BetongProcessor::padId (p, "rev"), revButton);
    }
   #if BETONG_XL
    if (p != shownXlPad)
    {
        shownXlPad = p;
        kBlend.attach (s, BetongProcessor::padId (p, "blend"), "BLEND");
        kTon.attach (s, BetongProcessor::padId (p, "ton"), "TON");
        kKar.attach (s, BetongProcessor::padId (p, "kar"), utf8 ("KARAKTÄR"));
        kLen.attach (s, BetongProcessor::padId (p, "len"), utf8 ("LÄNGD"));
        engAtt.reset();
        engAtt = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (s, BetongProcessor::padId (p, "eng"), engBox);
        kSDjup.attach (s, BetongProcessor::padId (p, "sdjup"), "DJUP");
        kSStorl.attach (s, BetongProcessor::padId (p, "sstorl"), "STORLEK");
        smodeAtt.reset();
        smodeAtt = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (s, BetongProcessor::padId (p, "smode"), smodeBox);
    }
   #endif
    for (auto& r : rows) r->refresh();
   #if BETONG_XL
    {
        const auto pat = proc.getPattern();
        for (int i = 0; i < kLanes; ++i)
        {
            // första ordet i ljudets namn, kort nog att få plats på knappen
            auto nm = padName (proc, pat.lanes[(size_t) i].pad).toUpperCase().upToFirstOccurrenceOf (" ", false, false);
            if (nm.length() > 6) nm = nm.substring (0, 6);
            rollButtons[(size_t) i].setButtonText (juce::String (i + 1) + "\n" + nm);
        }
    }
   #endif
    if (kIsSmidet)
    {
        for (int i = 0; i < kLanes; ++i) rows[(size_t) i]->setVisible (i == proc.selectedLane);
        soundButton.setButtonText (utf8 ("Ljud: ") + padName (proc, proc.getPattern().lanes[(size_t) proc.selectedLane].pad) + utf8 ("  ▾"));
    }
    if (euclidPanel != nullptr && euclidPanel->isVisible()) euclidPanel->refresh();
    if (ringView != nullptr) ringView->repaint();
    refreshPresetBoxes();
    library.repaint();
    wave.refresh();
    pads.repaint();
    repaint();
}

void BetongContent::refreshPresetBoxes()
{
    auto setBox = [] (juce::ComboBox& box, const juce::String& name)
    {
        for (int i = 0; i < box.getNumItems(); ++i)
            if (box.getItemText (i) == name) { box.setSelectedItemIndex (i, juce::dontSendNotification); return; }
        box.setText (name.isEmpty() ? juce::String ("-") : name, juce::dontSendNotification);
    };
    setBox (kitBox, proc.currentKit);
    setBox (patternBox, proc.currentPatternName);
    setBox (fxBox, proc.currentFx);
    seenVersion = proc.stateVersion.load();
}

void BetongContent::timerCallback()
{
    if (lowPage == 3)
    {
        const int u = proc.utbrottNu.load();
        if (u >= 0) { ubShown = u; ubHold = 12; } else if (ubHold > 0) --ubHold;
        repaint (lowArea);
    }
    if (proc.stateVersion.load() != seenVersion) selectionChanged();
   #if BETONG_XL
    if (lowPage == 4) repaint (hybridInfo);
    if (lowPage == 6 && tidRemsa != nullptr && proc.seqRunning.load()) tidRemsa->repaint();
   #endif
    pads.tick();
    for (auto& r : rows) r->grid.repaint();
    if (ringView != nullptr && ringView->isVisible()) ringView->repaint();
    if (motorPanel != nullptr && motorPanel->isVisible()) motorPanel->tick();
    {
        const auto pre = utf8 ("MORF→") + juce::String::charToString ((juce::juce_wchar) ('A' + (int) proc.getParam ("morphTo")));
        if (morphSlider.prefix != pre) { morphSlider.prefix = pre; morphSlider.updateText(); morphSlider.repaint(); }
    }

    const bool host = proc.hostPlaying.load();
    playButton.setButtonText (proc.midiInMode.load() ? utf8 ("MIDI") : host ? utf8 ("DAW") : (playButton.getToggleState() ? utf8 ("STOPP") : utf8 ("SPELA")));
    playButton.setEnabled (! host);
    undoButton.setEnabled (proc.canUndo());
    // scenknappar: aktiv = fylld, köad = blinkar
    if (++blinkCount >= 8) { blinkCount = 0; blinkOn = ! blinkOn; }
    for (int i = 0; i < kScenes; ++i)
    {
        auto& b = sceneButtons[(size_t) i];
        const bool active = proc.getScene() == i, queued = proc.getQueuedScene() == i;
        b.setToggleState (active || (queued && blinkOn), juce::dontSendNotification);
        b.setColour (juce::TextButton::buttonOnColourId, queued ? cold : sodium);
    }
    auto hr = headerArea;
    repaint (hr.removeFromRight (120));
}

void BetongContent::paint (juce::Graphics& g)
{
    g.fillAll (ground);

    // header
    drawPanel (g, headerArea, {});
    auto h = headerArea.reduced (12, 6);
    auto logo = h.removeFromLeft (140);
    g.setColour (sodium);
    g.setFont (juce::FontOptions (31.0f, juce::Font::bold).withHorizontalScale (0.78f));
    if (betong::kIsXl)
    {
        auto row = logo.removeFromTop (30);
        auto font = juce::FontOptions (31.0f, juce::Font::bold).withHorizontalScale (0.78f);
        const int w = juce::roundToInt (juce::GlyphArrangement::getStringWidth (juce::Font (font), "BETONG")) + 4;
        g.drawText ("BETONG", row.removeFromLeft (w), juce::Justification::centredLeft);
        auto badge = row.removeFromLeft (30).withSizeKeepingCentre (28, 18);
        g.fillRoundedRectangle (badge.toFloat(), 3.0f);
        g.setColour (ground);
        g.setFont (juce::FontOptions (13.0f, juce::Font::bold));
        g.drawText ("XL", badge, juce::Justification::centred);
    }
    else
        g.drawText (BETONG_PRODUCT_NAME, logo.removeFromTop (30), juce::Justification::centredLeft);
    g.setColour (muted);
    g.setFont (juce::FontOptions (9.5f));
    g.drawText (utf8 (BETONG_TAGLINE " · MASKINHALLEN"), logo, juce::Justification::topLeft);

    auto bpmArea = headerArea.reduced (12, 6).removeFromRight (80);
    g.setColour (muted);
    g.setFont (juce::FontOptions (9.0f));
    g.drawText (proc.hostPlaying.load() ? utf8 ("BPM · VÄRD") : utf8 ("BPM"), bpmArea.removeFromTop (14), juce::Justification::centredLeft);
    g.setColour (text);
    g.setFont (juce::FontOptions (23.0f, juce::Font::bold).withHorizontalScale (0.8f));
    g.drawText (juce::String (proc.currentBpm.load(), 1), bpmArea.removeFromTop (26), juce::Justification::centredLeft);

    // vågform + pads (BETONG) eller smedjepanelen (SMIDET)
    if (kIsSmidet)
    {
        drawPanel (g, forgeArea, utf8 ("SMEDJAN · SPÅR ") + juce::String (proc.selectedLane + 1), utf8 ("Klicka på en ring för att välja spår"));
    }
    else
    {
        drawPanel (g, waveArea, utf8 ("SAMPLING · PAD ") + juce::String (proc.selectedPad + 1));
        drawPanel (g, padsArea, "PADS", proc.lastSlapp.isNotEmpty() ? utf8 ("SLÄPP IN: ") + proc.lastSlapp
                                                                    : utf8 ("Klick spelar · högerklick väljer ljud · dra in filer"));
    }

    // sidopanel
    if (sidePage == PageMotor)
        drawPanel (g, sideArea, "MOTOR", utf8 ("alla spår"));
    else
    {
        drawPanel (g, sideArea, utf8 ("SPÅR ") + juce::String (proc.selectedLane + 1),
                   "PAD " + juce::String (proc.selectedPad + 1));
        g.setColour (line);
        g.drawHorizontalLine (sideArea.getY() + 170, (float) sideArea.getX() + 12, (float) sideArea.getRight() - 12);
    }

    // sequencer
    drawPanel (g, seqArea, kIsSmidet ? utf8 ("SMEDJANS RINGAR") : juce::String ("SEQUENCER"));

    // den nedre delen: en panel med flikar
    if (kIsSmidet)
    {
        const char* fxTitles[] = { "DUB-DELAY", "RUMBLE", "MASTER", "PERFORMANCE · INTERNT TEMPO" };
        for (int i = 0; i < 4; ++i) drawPanel (g, fxArea[i], utf8 (fxTitles[i]));
        drawPanel (g, fricArea, "FRIKTION", {});
        return;
    }
    drawPanel (g, lowArea, {});
    if (lowPage == 1)
    {
        // små rubriker över varje grupp
        const char* t[3] = { "DUB-DELAY", "RUMBLE", "MASTER" };
        for (int i = 0; i < 3; ++i)
        {
            g.setColour (muted); g.setFont (juce::FontOptions (9.5f, juce::Font::bold));
            g.drawText (utf8 (t[i]), fxArea[i].withHeight (14), juce::Justification::centredLeft);
            if (i > 0) { g.setColour (line); g.drawVerticalLine (fxArea[i].getX() - 6, (float) fxArea[i].getY(), (float) fxArea[i].getBottom()); }
        }
    }
    if (lowPage == 3)
    {
        auto txt = [&] (juce::Rectangle<int> r, const juce::String& head, const juce::String& body, juce::Colour c)
        {
            g.setColour (muted); g.setFont (juce::FontOptions (9.5f, juce::Font::bold));
            g.drawText (head, r.removeFromTop (16), juce::Justification::centredLeft);
            g.setColour (c); g.setFont (juce::FontOptions (11.0f, juce::Font::bold));
            g.drawFittedText (body, r.removeFromTop (44), juce::Justification::topLeft, 3, 1.0f);
        };
        static const char* ub[4] = { "DUBKAST", "FILTERDYK", "STUTTERSKUR", "RUMSVÄLL" };
        txt (livInfo.withTrimmedTop (14), utf8 ("JUST NU"), ubHold > 0 ? utf8 (ub[ubShown]) : utf8 ("—"), cold);
        const int fill = juce::roundToInt (proc.fangaFill.load() * 4.0f);
        txt (fangaInfo.withTrimmedTop (14), utf8 ("FÅNGA"),
             fangaMsg.isNotEmpty() ? fangaMsg : (fill > 0 ? juce::String (fill) + utf8 (" takter på bandet. Tryck FÅNGA.") : utf8 ("Tryck play: bandet spelar in det du hör.")), text);
        txt (navInfo.withTrimmedTop (14), "NAV", proc.navLive.load() ? utf8 ("Skickar gung och kick") : utf8 ("Av"), proc.navLive.load() ? cold : muted);
    }
    if (lowPage == 2)
    {
        g.setColour (muted); g.setFont (juce::FontOptions (9.5f, juce::Font::bold));
        g.drawText (utf8 ("INTERNT TEMPO OCH MIDI"), fxArea[3].withHeight (14), juce::Justification::centredLeft);
    }
   #if BETONG_XL
    if (lowPage == 4)
    {
        const int pad = proc.selectedPad;
        g.setColour (muted); g.setFont (juce::FontOptions (9.5f, juce::Font::bold));
        g.drawText (utf8 ("SYNTRÖST · PAD ") + juce::String (pad + 1), hybridArea.withHeight (14), juce::Justification::centredLeft);
        g.drawText (utf8 ("SAMPELLÄGE"), sampleModeArea.withY (hybridArea.getY()).withHeight (14), juce::Justification::centredLeft);
        g.setColour (line);
        g.drawVerticalLine (sampleModeArea.getX() - 9, (float) hybridArea.getY() + 2, (float) hybridArea.getBottom());
        {
            static const char* hints[4] = { "Samplet rakt", "Svajande läshuvud", "Början upprepas", "Utsträckt med korn" };
            const int m = juce::jlimit (0, 3, (int) proc.getParam (BetongProcessor::padId (pad, "smode")));
            g.setColour (muted); g.setFont (juce::FontOptions (10.0f));
            g.drawFittedText (utf8 (hints[m]), sampleModeHint, juce::Justification::topLeft, 2, 1.0f);
        }
        // blend-mätaren: sampel till vänster, synt till höger
        auto info = hybridInfo;
        const float bl = proc.getParam (BetongProcessor::padId (pad, "blend"));
        const bool tom = proc.getPad (pad).sample == nullptr;
        g.setFont (juce::FontOptions (9.5f, juce::Font::bold));
        auto lab = info.removeFromTop (14);
        g.setColour (muted);
        g.drawText (utf8 ("SAMPEL"), lab, juce::Justification::centredLeft);
        g.drawText (utf8 ("SYNT"), lab, juce::Justification::centredRight);
        auto bar = info.removeFromTop (14).reduced (0, 3);
        g.setColour (line); g.fillRoundedRectangle (bar.toFloat(), 3.0f);
        const float sw = std::cos (bl * juce::MathConstants<float>::halfPi), yw = std::sin (bl * juce::MathConstants<float>::halfPi);
        const int mid = bar.getCentreX();
        g.setColour (cold.withAlpha (0.85f));
        g.fillRect (bar.withRight (mid).withLeft (mid - juce::roundToInt ((float) (bar.getWidth() / 2) * (tom ? 0.0f : sw))));
        g.setColour (sodium);
        g.fillRect (bar.withLeft (mid).withWidth (juce::roundToInt ((float) (bar.getWidth() / 2) * (tom ? 1.0f : yw))));
        info.removeFromTop (6);
        g.setColour (text); g.setFont (juce::FontOptions (11.0f, juce::Font::bold));
        const juce::String msg = tom ? utf8 ("Padden är tom: bara synten spelar.")
                               : bl < 0.01f ? utf8 ("Bara sampel. Vrid BLEND för att lägga synten under.")
                               : bl > 0.99f ? utf8 ("Bara synt. Samplet vilar.")
                               : utf8 ("Sampel och synt tillsammans.");
        g.drawFittedText (msg, info, juce::Justification::topLeft, 2, 1.0f);
    }
   #if BETONG_XL
    if (lowPage == 6)
    {
        g.setColour (muted); g.setFont (juce::FontOptions (9.5f, juce::Font::bold));
        g.drawText (utf8 ("TID PER 16-DEL · TAKTEN HÅLLER"), tidRemsa->getBounds().withY (tidArea.getY()).withHeight (14), juce::Justification::centredLeft);
    }
   #endif
    if (lowPage == 5)
    {
        g.setColour (muted); g.setFont (juce::FontOptions (9.5f, juce::Font::bold));
        g.drawText (utf8 ("RULLA · HÅLL ETT SPÅR"), perfRollArea.withY (perfArea.getY()).withHeight (14), juce::Justification::centredLeft);
        g.drawText (utf8 ("LOOPA"), perfLoopArea.withY (perfArea.getY()).withHeight (14), juce::Justification::centredLeft);
        g.drawText (utf8 ("MANGLA · HÅLL"), perfHoldArea.withY (perfArea.getY()).withHeight (14), juce::Justification::centredLeft);
        g.setColour (line);
        for (auto* r : { &perfLoopArea, &perfHoldArea }) g.drawVerticalLine (r->getX() - 8, (float) perfArea.getY() + 2, (float) perfArea.getBottom());
        const float rv = (float) rampSlider.getValue();
        g.setColour (muted); g.setFont (juce::FontOptions (9.0f, juce::Font::bold));
        g.drawText (utf8 ("RAMP ") + (std::abs (rv) < 0.01f ? utf8 ("JÄMN") : rv > 0 ? utf8 ("VÄXER") : utf8 ("TONAR UT")),
                    rampSlider.getBounds().translated (0, -12).withHeight (12), juce::Justification::centredLeft);
    }
   #endif
}

void BetongContent::resized()
{
    // KOMPAKT: 1100 x 714. Huvud, mitten (sampling, pads, spåret), sequencern och en nedre panel med flikar.
    auto r = getLocalBounds().reduced (12);
    headerArea = r.removeFromTop (52);
    r.removeFromTop (8);
    auto mid = r.removeFromTop (236);
    r.removeFromTop (8);
    lowArea = r.removeFromBottom (124);
    r.removeFromBottom (8);
    seqArea = r;
    fricArea = lowArea;

    // header
    {
        auto h = headerArea.reduced (12, 8);
        h.removeFromLeft (140);
        h.removeFromRight (84);
        auto knobs = h.removeFromRight (104);
        crazyKnob.setBounds (knobs.removeFromLeft (52).expanded (0, 6));
        swingKnob.setBounds (knobs.removeFromLeft (52).expanded (0, 6));
        h.removeFromRight (6);
        undoButton.setBounds (h.removeFromRight (54).reduced (0, 3));
        h.removeFromRight (4);
        diceAll.setBounds (h.removeFromRight (66).reduced (0, 3)); h.removeFromRight (3);
        dicePattern.setBounds (h.removeFromRight (92).reduced (0, 3)); h.removeFromRight (3);
        diceFx.setBounds (h.removeFromRight (52).reduced (0, 3)); h.removeFromRight (3);
        diceKit.setBounds (h.removeFromRight (58).reduced (0, 3)); h.removeFromRight (8);
        const int w = (h.getWidth() - 8) / 3;
        kitBox.setBounds (h.removeFromLeft (w).reduced (0, 5)); h.removeFromLeft (4);
        patternBox.setBounds (h.removeFromLeft (w).reduced (0, 5)); h.removeFromLeft (4);
        fxBox.setBounds (h.reduced (0, 5));
    }

    // mitten
    sideArea = mid.removeFromRight (404);
    mid.removeFromRight (8);
    waveArea = mid.removeFromTop (86);
    mid.removeFromTop (8);
    padsArea = mid;
    {
        auto w = waveArea.reduced (10, 6);
        auto top = w.removeFromTop (22);
        top.removeFromLeft (110);
        chopButton.setBounds (top.removeFromRight (96)); top.removeFromRight (4);
        sensitivity.setBounds (top.removeFromRight (110).reduced (0, 1)); top.removeFromRight (4);
        chopMode.setBounds (top.removeFromRight (84)); top.removeFromRight (4);
        libButton.setBounds (top.removeFromRight (66)); top.removeFromRight (4);
        loadButton.setBounds (top.removeFromRight (76)); top.removeFromRight (4);
        slappButton.setBounds (top.removeFromRight (76));
        w.removeFromTop (4);
        wave.setBounds (w);
    }
    pads.setBounds (padsArea.reduced (10, 6).withTrimmedTop (20));
    library.setBounds (waveArea.getUnion (padsArea));

    // sidopanel: spårets filter (2 rader rattar) + pad
    {
        auto s = sideArea.reduced (10, 6);
        auto tabs = s.removeFromTop (22).withTrimmedBottom (2);
        tabs.removeFromLeft (64);
        tabFilter.setBounds (tabs.removeFromLeft (70)); tabs.removeFromLeft (4);
        tabEuclid.setBounds (tabs.removeFromLeft (70)); tabs.removeFromLeft (4);
        tabMotor.setBounds (tabs.removeFromLeft (70));
        euclidPanel->setBounds (s.withHeight (22 + 4 + 56 + 56));
        motorPanel->setBounds (s.withTrimmedTop (2));
        auto typeRow = s.removeFromTop (22);
        filterType.setBounds (typeRow.removeFromLeft (110));
        s.removeFromTop (4);
        auto row1 = s.removeFromTop (56);
        auto row2 = s.removeFromTop (56);
        const int kw = row1.getWidth() / 6;
        for (auto* k : { &kCut, &kRes, &kDrive, &kEnv, &kDec, &kLaneDrag }) k->setBounds (row1.removeFromLeft (kw));
        for (auto* k : { &kCrush, &kSendA, &kSendB, &kVol, &kPan, &kLaneSwing }) k->setBounds (row2.removeFromLeft (kw));
        s.removeFromTop (8);
        auto padRow = s.removeFromTop (56);
        for (auto* k : { &kPitch, &kDecay, &kPadVol, &kPadPan }) k->setBounds (padRow.removeFromLeft (kw));
        padRow.removeFromLeft (8);
        revButton.setBounds (padRow.withSizeKeepingCentre (padRow.getWidth(), 26));
    }

    // sequencer
    {
        auto s = seqArea.reduced (10, 6);
        auto head = s.removeFromTop (22).withTrimmedBottom (2);
        head.removeFromLeft (96);
        for (auto& b : sceneButtons) { b.setBounds (head.removeFromLeft (26)); head.removeFromLeft (3); }
        head.removeFromLeft (4);
        copyScene.setBounds (head.removeFromLeft (88));
        head.removeFromLeft (6);
        fillButton.setBounds (head.removeFromLeft (52));
        head.removeFromLeft (8);
        svajSlider.setBounds (head.removeFromLeft (92));
        head.removeFromLeft (4);
        glitchSlider.setBounds (head.removeFromLeft (92));
        head.removeFromLeft (4);
        densSlider.setBounds (head.removeFromLeft (104));
        head.removeFromLeft (8);
        ringButton.setBounds (head.removeFromLeft (52));
        head.removeFromLeft (4);
        motorButton.setBounds (head.removeFromLeft (110));
        head.removeFromLeft (4);
        breedButton.setBounds (head.removeFromLeft (54));
        head.removeFromLeft (4);
        kodButton.setBounds (head.removeFromRight (44));
        head.removeFromRight (4);
        morphSlider.setBounds (head.removeFromLeft (juce::jmin (104, head.getWidth())));
        const int rh = s.getHeight() / kLanes;
        ringView->setBounds (s);
        for (auto& row : rows) row->setBounds (s.removeFromTop (rh));
    }

    // den nedre panelen: flikarna och innehållet på samma plats
    {
        auto a = lowArea.reduced (10, 6);
        auto tabs = a.removeFromTop (22);
        const int tabW = kLowTabs > 6 ? 84 : 92;
        for (int i = 0; i < kLowTabs; ++i) { lowTab[i].setBounds (tabs.removeFromLeft (tabW)); tabs.removeFromLeft (4); }
        a.removeFromTop (4);
       #if BETONG_XL
        // HYBRID: motor + tärningar till vänster, fyra rattar, blend-mätaren till höger
        {
            hybridArea = a;
            auto h = a.withTrimmedTop (16);
            auto left = h.removeFromLeft (170);
            engBox.setBounds (left.removeFromTop (24));
            left.removeFromTop (6);
            auto dr = left.removeFromTop (26);
            hybridDice.setBounds (dr.removeFromLeft (82)); dr.removeFromLeft (6);
            hybridDiceAll.setBounds (dr);
            h.removeFromLeft (14);
            for (auto* k : { &kBlend, &kTon, &kKar, &kLen }) k->setBounds (h.removeFromLeft (66));
            h.removeFromLeft (10);
            auto btn = h.removeFromLeft (104);
            synthOnly.setBounds (btn.removeFromTop (26)); btn.removeFromTop (6);
            sampleOnly.setBounds (btn.removeFromTop (26));
            h.removeFromLeft (18);
            sampleModeArea = h.removeFromLeft (128 + 2 * 66);
            {
                auto sm = sampleModeArea;
                auto col = sm.removeFromLeft (128);
                smodeBox.setBounds (col.removeFromTop (24));
                for (auto* k : { &kSDjup, &kSStorl }) k->setBounds (sm.removeFromLeft (66));
                sampleModeHint = col.withTrimmedTop (6);
            }
            h.removeFromLeft (18);
            hybridInfo = h.withTrimmedRight (8);
        }
        // PERFORMANCE: rulla (8 spår + takt + ramp), loopa och mangla
        {
            perfArea = a;
            auto p = a.withTrimmedTop (16);
            perfRollArea = p.removeFromLeft (8 * 64 + 6 + 96);
            {
                auto r = perfRollArea;
                auto ctl = r.removeFromRight (96);
                r.removeFromRight (6);
                for (auto& b : rollButtons) { b.setBounds (r.removeFromLeft (64).reduced (2, 0).withHeight (juce::jmin (r.getHeight(), 62))); }
                rollRate.setBounds (ctl.removeFromTop (24));
                ctl.removeFromTop (16);
                rampSlider.setBounds (ctl.removeFromTop (20));
            }
            p.removeFromLeft (16);
            perfLoopArea = p.removeFromLeft (3 * 54);
            {
                auto r = perfLoopArea.withHeight (juce::jmin (perfLoopArea.getHeight(), 62));
                for (auto& b : loopButtons) b.setBounds (r.removeFromLeft (54).reduced (2, 0));
            }
            p.removeFromLeft (16);
            perfHoldArea = p;
            {
                auto r = perfHoldArea.withHeight (juce::jmin (perfHoldArea.getHeight(), 62));
                const int w = r.getWidth() / 4;
                for (auto& b : holdButtons) b.setBounds (r.removeFromLeft (w).reduced (2, 0));
            }
        }
       #endif

       #if BETONG_XL
        // TID: remsan, knapparna och KRYP
        {
            tidArea = a;
            auto t = a.withTrimmedTop (16);
            auto kr = t.removeFromRight (70);
            kKryp.setBounds (kr.removeFromTop (juce::jmin (kr.getHeight(), 70)));
            t.removeFromRight (6);
            auto hk = t.removeFromRight (56);
            krypHem.setBounds (hk.withSizeKeepingCentre (52, 24).translated (0, 6));
            t.removeFromRight (16);
            auto kn = t.removeFromRight (96);
            tidPaBtn.setBounds (kn.removeFromTop (22)); kn.removeFromTop (4);
            tidSlump.setBounds (kn.removeFromTop (20)); kn.removeFromTop (4);
            tidRak.setBounds (kn.removeFromTop (20));
            t.removeFromRight (12);
            tidRemsa->setBounds (t);
        }
       #endif
        // FRIKTION
        {
            auto f = a;
            auto head = tabs.withTrimmedLeft (8);
            pocketDice.setBounds (head.removeFromLeft (150).reduced (0, 1));
            head.removeFromLeft (6);
            polyButton.setBounds (head.removeFromLeft (150).reduced (0, 1));
            head.removeFromLeft (6);
            gridButton.setBounds (head.removeFromLeft (70).reduced (0, 1));
            auto knobs = f.removeFromLeft (7 * 70);
            for (auto* k : { &kPocket, &kTroghet, &kHuman, &kInterlock, &kMRatchet, &kVDecay, &kGlue }) k->setBounds (knobs.removeFromLeft (70));
            f.removeFromLeft (12);
            weave->setBounds (f);
        }
        // EFFEKTER: dub-delay, rumble och master på en rad
        {
            auto e = a;
            auto layoutKnobs = [] (juce::Rectangle<int> area, std::initializer_list<Knob*> knobs)
            {
                const int kw = area.getWidth() / (int) knobs.size();
                for (auto* k : knobs) k->setBounds (area.removeFromLeft (kw));
            };
            fxArea[0] = e.removeFromLeft (390); e.removeFromLeft (12);
            fxArea[1] = e.removeFromLeft (330); e.removeFromLeft (12);
            fxArea[2] = e;
            auto d = fxArea[0].withTrimmedTop (14);
            auto dl = d.removeFromLeft (80);
            delayTime.setBounds (dl.removeFromTop (24)); dl.removeFromTop (6);
            freezeButton.setBounds (dl.removeFromTop (24));
            d.removeFromLeft (6);
            layoutKnobs (d, { &kDFb, &kDTone, &kDWob, &kDRet });
            layoutKnobs (fxArea[1].withTrimmedTop (14), { &kRSize, &kRDrive, &kRCut, &kRDuck, &kRRet });
            layoutKnobs (fxArea[2].withTrimmedTop (14), { &kSweep, &kMCrush, &kClip, &kOut });
        }
        // LEVANDE
        {
            auto l = a.withTrimmedTop (14);
            kLiv.setBounds (l.removeFromLeft (80));
            kUtbrott.setBounds (l.removeFromLeft (80));
            livInfo = l.removeFromLeft (170);
            l.removeFromLeft (20);
            auto fc = l.removeFromLeft (110);
            fangaButton.setBounds (fc.removeFromTop (34).reduced (0, 2));
            fc.removeFromTop (4);
            fangaLen.setBounds (fc.removeFromTop (24));
            fangaInfo = l.removeFromLeft (290).reduced (8, 0);
            l.removeFromLeft (20);
            navButton.setBounds (l.removeFromLeft (80).withSizeKeepingCentre (80, 30));
            navInfo = l.reduced (8, 0);
        }
        // SPELA
        {
            fxArea[3] = a;
            auto pf = a.withTrimmedTop (16);
            auto mrow = pf.removeFromLeft (420).withSizeKeepingCentre (420, 24);
            midiInButton.setBounds (mrow.removeFromLeft (84));
            mrow.removeFromLeft (6);
            const int half = (mrow.getWidth() - 6) / 2;
            midiMapBox.setBounds (mrow.removeFromLeft (half));
            mrow.removeFromLeft (6);
            midiOutBox.setBounds (mrow);
            pf.removeFromLeft (20);
            stutterButton.setBounds (pf.removeFromLeft (110).withSizeKeepingCentre (110, 40));
            pf.removeFromLeft (6);
            stutLen.setBounds (pf.removeFromLeft (64).withSizeKeepingCentre (64, 24));
            pf.removeFromLeft (20);
            playButton.setBounds (pf.removeFromLeft (90).withSizeKeepingCentre (90, 40));
            pf.removeFromLeft (12);
            bpmKnob.setBounds (pf.removeFromLeft (64));
           #if BETONG_XL
            pf.removeFromLeft (20);
            egnaUtBtn.setBounds (pf.removeFromLeft (140).withSizeKeepingCentre (140, 28));
           #endif
        }
    }

    logoArea = headerArea.reduced (12, 6).removeFromLeft (140);
    about.setBounds (getLocalBounds());
    if (kIsSmidet) layoutSmidet();
}

void BetongContent::layoutSmidet()
{
    auto r = getLocalBounds().reduced (16);
    r.removeFromTop (64 + 12);
    r.removeFromBottom (96 + 12);
    auto right = r.removeFromRight (452);
    r.removeFromRight (12);
    seqArea = r;
    sideArea = right.removeFromTop (296);
    right.removeFromTop (12);
    forgeArea = right;
    waveArea = padsArea = {};

    auto s = seqArea.reduced (12, 8);
    auto head = s.removeFromTop (24).withTrimmedBottom (3);
    head.removeFromLeft (150);
    for (auto& b : sceneButtons) { b.setBounds (head.removeFromLeft (30)); head.removeFromLeft (3); }
    head.removeFromLeft (6);
    copyScene.setBounds (head.removeFromLeft (92)); head.removeFromLeft (6);
    fillButton.setBounds (head.removeFromLeft (56)); head.removeFromLeft (8);
    svajSlider.setBounds (head.removeFromLeft (110)); head.removeFromLeft (4);
    glitchSlider.setBounds (head.removeFromLeft (110)); head.removeFromLeft (4);
    densSlider.setBounds (head.removeFromLeft (juce::jmin (130, head.getWidth())));
    ringView->setBounds (s.withTrimmedTop (4));

    auto f = forgeArea.reduced (12, 8);
    f.removeFromTop (24);
    auto knobs = f.removeFromTop (112);
    kHammer.setBounds (knobs.removeFromLeft (108));
    kGlow.setBounds (knobs.removeFromLeft (108));
    knobs.removeFromLeft (12);
    auto btns = knobs.withSizeKeepingCentre (knobs.getWidth(), 76);
    soundButton.setBounds (btns.removeFromTop (36));
    btns.removeFromTop (8);
    loadOwnButton.setBounds (btns);
    f.removeFromTop (10);
    const auto laneArea = f.removeFromTop (64);
    for (auto& row : rows) row->setBounds (laneArea);
}

void BetongContent::loadFileForLane (int lane)
{
    const int pad = proc.getPattern().lanes[(size_t) lane].pad;
    chooser = std::make_unique<juce::FileChooser> (utf8 ("Ladda egen sampling till spår ") + juce::String (lane + 1), juce::File(), BetongProcessor::audioWildcard);
    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles, [this, pad] (const juce::FileChooser& fc)
    {
        if (fc.getResult().existsAsFile() && proc.loadFileToPad (pad, fc.getResult())) proc.triggerPad (pad);
        selectionChanged();
        if (ringView) ringView->repaint();
    });
}

void BetongContent::showLaneMenu (int lane)
{
    const auto l = proc.getPattern().lanes[(size_t) lane];
    juce::PopupMenu m;
    m.addSectionHeader (utf8 ("SPÅR ") + juce::String (lane + 1));
    m.addItem (1, "Mute", true, l.mute);
    m.addItem (2, "Solo", true, l.solo);
    m.addItem (3, utf8 ("Lås mot slump"), true, l.lock);
    m.addItem (4, utf8 ("Euklid"), true, l.euclid);
    m.addSeparator();
    m.addItem (5, utf8 ("Välj ljud ur biblioteket..."));
    m.addItem (6, utf8 ("Ladda egen sampling..."));
    m.addItem (7, utf8 ("Provlyssna"));
    m.addSeparator();
    m.addItem (8, utf8 ("Avmuta alla spår"));
    m.addItem (9, utf8 ("Stäng av all solo"));
    m.showMenuAsync (juce::PopupMenu::Options(), [this, lane] (int r)
    {
        if (r == 0) return;
        if (r == 1) proc.editLane (lane, [] (Lane& x) { x.mute = ! x.mute; });
        else if (r == 2) proc.editLane (lane, [] (Lane& x) { x.solo = ! x.solo; });
        else if (r == 3) proc.editLane (lane, [] (Lane& x) { x.lock = ! x.lock; });
        else if (r == 4) proc.editLane (lane, [] (Lane& x)
        {
            if (! x.euclid) { int on = 0; for (int i = 0; i < x.length; ++i) on += x.steps[(size_t) i].on ? 1 : 0; x.hits = juce::jmax (1, on); }
            x.euclid = ! x.euclid;
        });
        else if (r == 5) { showLaneSoundMenu (ringView.get()); return; }
        else if (r == 6) { loadFileForLane (lane); return; }
        else if (r == 7) { proc.triggerPad (proc.getPattern().lanes[(size_t) lane].pad); return; }
        else if (r == 8) for (int i = 0; i < kLanes; ++i) proc.editLane (i, [] (Lane& x) { x.mute = false; });
        else if (r == 9) for (int i = 0; i < kLanes; ++i) proc.editLane (i, [] (Lane& x) { x.solo = false; });
        for (auto& row : rows) row->refresh();
        if (ringView) ringView->repaint();
    });
}

void BetongContent::showLaneSoundMenu (juce::Component* target)
{
    const int pad = proc.getPattern().lanes[(size_t) proc.selectedLane].pad;
    const auto names = proc.library().getNames();
    juce::PopupMenu m;
    m.addSectionHeader (utf8 ("LJUD FÖR SPÅR ") + juce::String (proc.selectedLane + 1) + " (PAD " + juce::String (pad + 1) + ")");
    auto addCat = [&] (const Category& cat)
    {
        juce::PopupMenu sub;
        for (int i = 0; i < names.size(); ++i)
            if (BuiltInLibrary::categoryOf (names[i]) == cat.prefix)
                sub.addItem (1000 + i, BuiltInLibrary::displayName (names[i]));
        m.addSubMenu (utf8 (cat.name), sub);
    };
    for (auto& cat : kCategories) if (juce::String (cat.prefix) == "F") addCat (cat);   // smedjan först
    for (auto& cat : kCategories) if (juce::String (cat.prefix) != "F") addCat (cat);
    m.addSeparator();
    m.addItem (1, utf8 ("Ladda fil..."));
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (target != nullptr ? target : &soundButton), [this, pad, names] (int r)
    {
        if (r >= 1000) { proc.loadBuiltInToPad (pad, names[r - 1000]); proc.triggerPad (pad); }
        else if (r == 1) loadFileForLane (proc.selectedLane);
        selectionChanged();
    });
}

void BetongContent::mouseDown (const juce::MouseEvent& e)
{
    if (logoArea.contains (e.getPosition())) { about.setVisible (true); about.toFront (false); }
}

void BetongContent::mouseMove (const juce::MouseEvent& e)
{
    setMouseCursor (logoArea.contains (e.getPosition()) ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor);
}

//==============================================================================
BetongEditor::BetongEditor (BetongProcessor& p) : AudioProcessorEditor (&p), proc (p)
{
    sprak::laddaOm();
    byggPanel();
    sprakKnapp.accent = BetongColours::sodium;
    sprakKnapp.onClick = [this]
    {
        sprak::sattEngelska (! sprak::engelska());
        // bygg om panelen efter klicket, aldrig mitt i det
        juce::Component::SafePointer<BetongEditor> self (this);
        juce::MessageManager::callAsync ([self] { if (self != nullptr) self->byggPanel(); });
    };
    addAndMakeVisible (sprakKnapp);
    addAndMakeVisible(rackPanel);
   #if BETONG_XL
    addChildComponent (licensRuta);
    licensRuta.setVisible (! licens::upplast().load());
   #endif
    // passa skärmen: gamla 13-tumsskärmar får en mindre start-storlek
    float scale = 1.0f;
    if (auto* d = juce::Desktop::getInstance().getDisplays().getPrimaryDisplay())
        scale = juce::jlimit (0.6f, 1.0f, (float) (d->userArea.getHeight() - 140) / (float) (BetongContent::H+40));
    setResizable (true, true);
    setResizeLimits (BetongContent::W / 2, (BetongContent::H+40) / 2, BetongContent::W * 3 / 2, (BetongContent::H+40) * 3 / 2);
    getConstrainer()->setFixedAspectRatio ((double) BetongContent::W / (BetongContent::H+40));
    setSize (juce::roundToInt (BetongContent::W * scale), juce::roundToInt ((BetongContent::H+40) * scale));
}

BetongEditor::~BetongEditor() = default;

void BetongEditor::byggPanel()
{
    content.reset();
    content = std::make_unique<BetongContent> (proc);
    sprak::oversattAllt (*content);
    addAndMakeVisible (*content);
    sprakKnapp.toFront (false);
    sprakKnapp.repaint();
    rackPanel.toFront(false);
   #if BETONG_XL
    licensRuta.texter();
    licensRuta.toFront (false);
   #endif
    resized();
}

void BetongEditor::resized()
{
    const float scale = (float) getWidth() / (float) BetongContent::W;
    if (content != nullptr)
    {
        content->setTransform (juce::AffineTransform::scale (scale));
        content->setBounds (0, 40, BetongContent::W, BetongContent::H);
    }
    // SV | EN uppe i högra hörnet av huvudet, i samma skala som panelen
    sprakKnapp.setTransform (juce::AffineTransform::scale (scale));
    sprakKnapp.setBounds (BetongContent::W - 16 - 4 - 38, 56 + 4, 38, 14);
    rackPanel.setTransform(juce::AffineTransform::scale(scale));
    rackPanel.setBounds(0,0,1100,rackPanel.height(754));
   #if BETONG_XL
    licensRuta.setBounds (getLocalBounds());
    licensRuta.toFront (false);
   #endif
}

//==============================================================================
void WeaveView::timerCallback()
{
    for (int l = 0; l < betong::kLanes; ++l)
    {
        const int h = proc.uiLaneHits[(size_t) l].load();
        if (h != seenHits[(size_t) l])
        {
            seenHits[(size_t) l] = h;
            flash[(size_t) l] = 1.0f;
            auto& p = trailPos[(size_t) l];
            trail[(size_t) l][(size_t) p] = proc.uiDragMs[(size_t) l].load();
            p = (p + 1) % kTrail;
        }
        auto bump = [] (std::atomic<int>& src, int& seen, float& f) { const int v = src.load(); if (v != seen) { seen = v; f = 1.0f; } };
        bump (proc.uiGhost[(size_t) l], seenGhost[(size_t) l], fS[(size_t) l]);
        bump (proc.uiDuck[(size_t) l], seenDuck[(size_t) l], fD[(size_t) l]);
        bump (proc.uiStut[(size_t) l], seenStut[(size_t) l], fR[(size_t) l]);
        for (auto* f : { &flash[(size_t) l], &fS[(size_t) l], &fD[(size_t) l], &fR[(size_t) l] }) *f *= 0.86f;
    }
    glue = juce::jmax (proc.uiGlue.load(), glue * 0.8f);
    repaint();
}

void WeaveView::paint (juce::Graphics& g)
{
    using namespace BetongColours;
    auto r = getLocalBounds().toFloat();
    g.setColour (ground);
    g.fillRoundedRectangle (r, 4.0f);
    g.setColour (line);
    g.drawRoundedRectangle (r.reduced (0.5f), 4.0f, 1.0f);

    auto head = r.removeFromTop (13.0f);
    g.setColour (muted);
    g.setFont (juce::FontOptions (9.0f, juce::Font::bold));
    g.drawText (utf8 ("VÄVEN · var slaget landar bakom rutnätet"), head.withTrimmedLeft (6.0f), juce::Justification::centredLeft, false);

    auto body = r.reduced (4.0f, 1.0f);
    const float labelW = 22.0f, flagW = 36.0f;
    const float x0 = body.getX() + labelW, x1 = body.getRight() - flagW;
    const float msMax = 100.0f;
    auto xAt = [&] (float ms) { return x0 + (x1 - x0) * juce::jlimit (0.0f, 1.0f, ms / msMax); };
    for (int ms = 10; ms < (int) msMax; ms += 10)
    {
        g.setColour (line.withAlpha (ms % 50 == 0 ? 1.0f : 0.5f));
        g.drawVerticalLine ((int) xAt ((float) ms), body.getY(), body.getBottom());
    }
    g.setColour (muted.withAlpha (0.7f));
    g.setFont (juce::FontOptions (8.0f));
    g.drawText ("50 ms", juce::Rectangle<float> (xAt (50.0f) + 2.0f, head.getY(), 40.0f, head.getHeight()), juce::Justification::centredLeft, false);

    const float rowH = body.getHeight() / (float) betong::kLanes;
    for (int l = 0; l < betong::kLanes; ++l)
    {
        auto row = juce::Rectangle<float> (body.getX(), body.getY() + rowH * (float) l, body.getWidth(), rowH);
        const auto col = lane (l);
        if (fD[(size_t) l] > 0.02f)
        {
            g.setColour (cold.withAlpha (0.22f * fD[(size_t) l]));
            g.fillRect (row.withLeft (x0).withRight (x1));
        }
        g.setColour (col.withAlpha (0.5f + 0.5f * flash[(size_t) l]));
        g.setFont (juce::FontOptions (9.0f, juce::Font::bold));
        g.drawText (juce::String (l + 1), row.withWidth (labelW - 4.0f), juce::Justification::centredRight, false);
        g.setColour (text.withAlpha (0.45f));
        g.drawVerticalLine ((int) x0, row.getY() + 1.0f, row.getBottom() - 1.0f);
        for (int i = 1; i < kTrail; ++i)
        {
            const int idx = (trailPos[(size_t) l] - 1 - i + kTrail * 2) % kTrail;
            g.setColour (col.withAlpha ((1.0f - (float) i / (float) kTrail) * 0.45f));
            g.fillEllipse (juce::Rectangle<float> (3.0f, 3.0f).withCentre ({ xAt (trail[(size_t) l][(size_t) idx]), row.getCentreY() }));
        }
        const float now = trail[(size_t) l][(size_t) ((trailPos[(size_t) l] - 1 + kTrail) % kTrail)];
        const float sz = 5.0f + 4.0f * flash[(size_t) l];
        g.setColour (col.withAlpha (0.4f + 0.6f * flash[(size_t) l]));
        g.fillEllipse (juce::Rectangle<float> (sz, sz).withCentre ({ xAt (now), row.getCentreY() }));
        auto flagArea = row.withLeft (x1 + 2.0f);
        const char* lt[3] = { "S", "D", "R" };
        const float fl[3] = { fS[(size_t) l], fD[(size_t) l], fR[(size_t) l] };
        g.setFont (juce::FontOptions (8.5f, juce::Font::bold));
        for (int k = 0; k < 3; ++k)
        {
            auto c = flagArea.removeFromLeft (flagW / 3.0f);
            g.setColour ((k == 1 ? cold : sodium).withAlpha (0.15f + 0.85f * fl[k]));
            g.drawText (lt[k], c, juce::Justification::centred, false);
        }
    }
    g.setColour (sodium.withAlpha (0.7f));
    g.fillRect (juce::Rectangle<float> (x0, r.getBottom() - 2.0f, (x1 - x0) * juce::jlimit (0.0f, 1.0f, glue), 2.0f));
}
