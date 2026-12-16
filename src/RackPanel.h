#pragma once
#include "PluginProcessor.h"
namespace lab {
using namespace juce;
class RackPanel final : public Component, private Timer, public FileDragAndDropTarget {
    using AP=AudioProcessorValueTreeState;
    struct Cell : Component {
        Label title;
        Slider slider;
        ComboBox box;
        std::unique_ptr<AP::SliderAttachment> sa;
        std::unique_ptr<AP::ComboBoxAttachment> ca;
        Cell(AP& ap, String key, String name,String items={}){
            title.setText(name,dontSendNotification);
            title.setJustificationType(Justification::centred);
            title.setColour(Label::textColourId,Colour(0xffddd5bf));
            addAndMakeVisible(title);
            if(items.isNotEmpty()){
                box.addItemList(StringArray::fromTokens(items,"|",""),1);
                box.setColour(ComboBox::backgroundColourId,Colour(0xff313735));
                addAndMakeVisible(box);
                ca=std::make_unique<AP::ComboBoxAttachment>(ap,key,box);
            } else {
                slider.setSliderStyle(Slider::RotaryHorizontalVerticalDrag);
                slider.setTextBoxStyle(Slider::TextBoxBelow,false,90,19);
                slider.setColour(Slider::rotarySliderFillColourId,Colour(0xffef8345));
                slider.setColour(Slider::rotarySliderOutlineColourId,Colour(0xff414643));
                slider.setColour(Slider::textBoxOutlineColourId,Colours::transparentBlack);
                addAndMakeVisible(slider);
                sa=std::make_unique<AP::SliderAttachment>(ap,key,slider);
                slider.setNumDecimalPlacesToDisplay(2);
            }
        }
        void resized() override{
            auto r=getLocalBounds().reduced(5,2);
            title.setBounds(r.removeFromTop(20));
            slider.setBounds(r); box.setBounds(r.withSizeKeepingCentre(r.getWidth(),30));
        }
        void paint(Graphics& g) override{
            g.setColour(Colour(0xff252a28));g.fillRoundedRectangle(getLocalBounds().toFloat(),5);
        }
    };
    BetongProcessor& proc;
    OwnedArray<Cell> cells;
    TextButton toggle{"ANALOG  /  XL"}, panic{"PANIK"}, compare{"A / B"}, reset{"RESET"}, action{"MIDI"}, copy{"KOPIERA"}, paste{"KLISTRA"},freeze{"FRYS"};
    ComboBox banks, page, pad;
    Label info;
    std::vector<float> memory;
    Colour orange{0xffef8345}, ink{0xff171918};
    bool expanded=false, bSide=false;
    int tab=0;
    void put(int i,float v){
        auto* p=proc.apvts.getParameter(id(i));
        p->beginChangeGesture();p->setValueNotifyingHost(p->convertTo0to1(jlimit(spec[i].lo,spec[i].hi,v)));p->endChangeGesture();
    }
    void addCell(int i){
        auto s=spec[i];
        cells.add(new Cell(proc.apvts,id(i),String::fromUTF8(s.name),String::fromUTF8(s.items)));
    }
    void refresh(){
        cells.clear();
        tab=jmax(0,page.getSelectedItemIndex());

        if(tab<2){for(int i=tab*15;i<(tab+1)*15;++i)addCell(i);}
        if(tab==2)for(int i=0;i<5;++i)addCell(30+5*pad.getSelectedItemIndex()+i);
        if(tab==2){
            addCell(110+2*pad.getSelectedItemIndex());addCell(111+2*pad.getSelectedItemIndex());
        }
        search.setVisible(tab==2);sounds.setVisible(tab==2);star.setVisible(tab==2);
        if(tab==3)for(auto key:{"vol","pan","drive","sendA","sendB"})
            for(int t=0;t<8;++t)cells.add(new Cell(proc.apvts,BetongProcessor::laneId(t,key),String(t+1)+"  "+String(key).toUpperCase()));
        for(auto* c:std::initializer_list<Component*>{&copy,&paste,&pad,&freeze})c->setVisible(tab==2);

        for(auto* c:cells)addAndMakeVisible(c);
        resized();repaint();
    }
    void profile(int index){
        if(index<0)return;

        // colour, gain, wear, filter, compressor, room, echo, DAC
        static constexpr float bank[][8]={
            {2,.28f,.22f,1,1,1,1,5},{1,.44f,.13f,3,2,2,2,2},{2,.25f,.31f,0,1,0,1,3},
            {1,.34f,.09f,1,3,1,3,1},{4,.46f,.49f,4,2,3,2,4},{3,.16f,.12f,0,1,2,3,1},
            {3,.36f,.25f,2,2,3,2,2},{1,.32f,.11f,1,3,1,1,5},{4,.31f,.57f,3,1,3,1,3}};
        const auto& row=bank[index];
        int keys[]={0,1,3,5,10,18,24};
        for(int i=0;i<7;++i)put(keys[i],row[i]);
        put(2,.76f);put(20,index==7?.54f:.18f);put(25,row[2]);put(26,row[2]*.7f);
        for(int i=0;i<16;++i)put(30+5*i,row[7]);

        info.setText(banks.getText(),dontSendNotification);
    }
    void timerCallback() override{
        // TIMER
        if(expanded)repaint();
    }
public:
    explicit RackPanel(BetongProcessor& p):proc(p){
        for(auto* c:std::initializer_list<Component*>{&toggle,&panic,&compare,&reset,&action,&copy,&paste,&banks,&page,&pad,&info,&freeze})addAndMakeVisible(c);
        for(auto* c:{&toggle,&panic,&compare,&reset,&action,&copy,&paste,&freeze}){
            c->setColour(TextButton::buttonColourId,Colour(0xff373d39));
            c->setColour(TextButton::buttonOnColourId,Colour(0xff934619));
        }
        toggle.setColour(TextButton::buttonColourId,Colour(0xff96461f));
        panic.setColour(TextButton::buttonColourId,Colour(0xff733631));
        panic.onClick=[this]{proc.rack.panic.store(true);};
        info.setColour(Label::textColourId,Colour(0xffd5cdb8));
        banks.setTextWhenNothingSelected("PROFIL");
        banks.onChange=[this]{profile(banks.getSelectedItemIndex());};
        toggle.onClick=[this]{
            expanded=!expanded;
            if(expanded)refresh();
            toggle.setButtonText(expanded?String::fromUTF8("STÄNG"):"ANALOG  /  XL");
            getParentComponent()->resized();
            toFront(false);
        };
        compare.onClick=[this]{
            for(int i=0;i<(int)memory.size();++i){
                float old=proc.rack[i];if(i!=9)put(i,memory[(size_t)i]);memory[(size_t)i]=old;
            }
            bSide=!bSide;compare.setButtonText(bSide?String::fromUTF8("B  →  A"):String::fromUTF8("A  →  B"));
        };
        for(auto s:spec)memory.push_back(s.init);
        reset.onClick=[this]{
            for(int i=0;i<(int)std::size(spec);++i)if(i!=9)put(i,spec[i].init);
            banks.setSelectedId(0,dontSendNotification);
        };

        banks.addItemList({String::fromUTF8("DÄCK"),"GJUTERI","DAMM","KRAFTVERK","ROST","KALLBETONG","MASKINRUM","UNDERJORD","EFTERSKIFT"},1);
        page.addItemList({String::fromUTF8("01   FÄRG  /  TRYCK"),"02   RUM  /  EKO","03   PAD  /  LAGER","04   MIXER"},1);
        for(int i=0;i<16;++i)pad.addItem("PAD  "+String(i+1),i+1);
        pad.setSelectedId(proc.selectedPad+1,dontSendNotification);
        pad.onChange=[this]{refresh();};
        freeze.setButtonText("SPELA");freeze.onClick=[this]{proc.triggerPad(pad.getSelectedItemIndex());};
        addAndMakeVisible(search);addAndMakeVisible(sounds);addAndMakeVisible(star);
        search.setTextToShowWhenEmpty(String::fromUTF8("Sök ljud..."),Colours::grey);
        favourites=proc.starred();
        search.onTextChange=[this]{populate();};
        sounds.onChange=[this]{
            if(sounds.getText().isNotEmpty()){
                proc.loadBuiltInToPad(pad.getSelectedItemIndex(),sounds.getText());
                proc.triggerPad(pad.getSelectedItemIndex());
            }
        };
        star.onClick=[this]{
            String name=sounds.getText();if(name.isEmpty())return;
            if(favourites.contains(name))favourites.removeString(name);else favourites.add(name);
            proc.saveStars(favourites);populate();sounds.setText(name,dontSendNotification);
        };
        populate();
        info.setText(String::fromUTF8("Välj profil för att färga ljudet"),dontSendNotification);
        action.setButtonText("MIDI  /  4 TAKT");
        action.onClick=[this]{
            auto f=proc.exportMidi(4);
            if(f.existsAsFile())f.revealToUser();
        };
        copy.onClick=[this]{
            int n=pad.getSelectedItemIndex();
            source=proc.getPad(n);
            settings[18]=proc.rack[110+2*n];settings[19]=proc.rack[111+2*n];
            for(int i=0;i<5;++i)settings[i]=proc.rack[30+n*5+i];
            int i=5;
            for(auto key:{"pitch","decay","rev","vol","pan","eng","blend","ton","kar","len","smode","sdjup","sstorl"})settings[i++]=proc.apvts.getParameter(BetongProcessor::padId(n,key))->getValue();
            info.setText("KOPIERAD  /  "+String(n+1),dontSendNotification);
        };
        paste.onClick=[this]{
            if(!source.sample)return;
            int n=pad.getSelectedItemIndex();
            proc.setPad(n,source.sample,source.start,source.end);
            put(110+2*n,settings[18]);put(111+2*n,settings[19]);
            for(int i=0;i<5;++i)put(30+n*5+i,settings[i]);
            int i=5;
            for(auto key:{"pitch","decay","rev","vol","pan","eng","blend","ton","kar","len","smode","sdjup","sstorl"}){
                auto* param=proc.apvts.getParameter(BetongProcessor::padId(n,key));
                param->beginChangeGesture();param->setValueNotifyingHost(settings[i++]);param->endChangeGesture();
            }
        };

        page.setSelectedId(1,dontSendNotification);
        page.onChange=[this]{refresh();};
        refresh();startTimerHz(24);
    }
    int height(int full)const{return expanded?full:40;}
    void resized() override {
        auto top=getLocalBounds().removeFromTop(40).reduced(10,6);
        toggle.setBounds(top.removeFromLeft(155));top.removeFromLeft(10);
        banks.setBounds(top.removeFromLeft(160));top.removeFromLeft(8);
        compare.setBounds(top.removeFromLeft(75));top.removeFromLeft(8);
        reset.setBounds(top.removeFromLeft(78));top.removeFromLeft(8);
        panic.setBounds(top.removeFromRight(76));top.removeFromRight(8);
        action.setBounds(top.removeFromRight(116));info.setBounds(top);
        page.setBounds(24,62,208,32);

        pad.setBounds(260,62,132,32);freeze.setBounds(404,62,95,32);
        copy.setBounds(510,62,105,32);paste.setBounds(624,62,105,32);
        search.setBounds(24,342,262,34);sounds.setBounds(302,342,424,34);star.setBounds(739,342,93,34);
        int cols=tab==3?8:tab==2?7:5, w=(1100-48)/cols, h=tab==3?119:190;
        for(int i=0;i<cells.size();++i)cells[i]->setBounds(24+i%cols*w,116+i/cols*h,w-7,h-8);

    }
    void paint(Graphics& g) override{
        g.fillAll(ink);
        g.setColour(orange);g.fillRect(0,39,getWidth(),1);
        if(!expanded)return;
        g.setFont(FontOptions(14.f,Font::bold));

        float gr=proc.rack.meter[0].load();
        g.drawText("GR   "+String(gr,1)+" dB",763,63,118,30,Justification::centredRight);
        g.setColour(Colour(0xff333935));g.fillRect(897,74,175,9);
        g.setColour(orange);g.fillRect(897,74,roundToInt(jlimit(0.f,1.f,gr/24)*175),9);
        if(tab==3)for(int t=0;t<8;++t){
            g.setColour(Colour(0xffadb962));g.fillRect(24+131*t,719,(int)(123*jlimit(0.f,1.f,proc.rack.velocity[t].load())),6);
        }
        if(tab==2){
            auto clip=proc.getPad(pad.getSelectedItemIndex());
            if(!clip.sample)return;
            auto& data=clip.sample->data;
            int n=data.getNumSamples();
            for(int x=0;x<1024 && n>0;++x){
                int first=(int)((int64_t)n*x/1024);
                auto range=data.findMinMax(0,first,jmin(n-first,jmax(1,n/1024)));
                g.setColour(first>=clip.start && first<clip.end?orange:Colours::grey);
                g.drawVerticalLine(36+x,545-130*range.getEnd(),546-130*range.getStart());
            }
        }

    }

    TextEditor search;
    ComboBox sounds;
    TextButton star{"FAVORIT"};
    StringArray favourites;
    void populate(){
        sounds.clear(dontSendNotification);int key=1;
        if(!favourites.isEmpty())sounds.addSectionHeading("FAVORITER");
        for(auto& n:favourites)sounds.addItem(n,key++);
        sounds.addSectionHeading("BIBLIOTEK");
        for(auto& n:proc.library().getNames())if(n.containsIgnoreCase(search.getText()))sounds.addItem(n,key++);
    }
    BetongProcessor::PadInfo source;
    float settings[20]{};
    bool isInterestedInFileDrag(const StringArray& f)override{return expanded && tab==2 && !f.isEmpty();}
    void filesDropped(const StringArray& f,int,int)override{
        if(!f.isEmpty())proc.loadFileToPad(pad.getSelectedItemIndex(),File(f[0]));
    }

};
}
