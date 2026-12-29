#include <JuceHeader.h>
#include <cmath>

class IBomTokFXProcessor;

// A compact native editor with a waveform, capture, region selection and WAV drag-out.
// This preview renders the selected region as a separate, time-aligned WAV layer.
class ExportDragButton : public juce::TextButton {
public:
    ExportDragButton() : juce::TextButton("DRAG TO PLAYLIST") {}
    std::function<void(const juce::MouseEvent&)> dragHandler;
    void mouseDrag(const juce::MouseEvent& e) override { if(dragHandler) dragHandler(e); }
};
class IBomTokEditor final : public juce::AudioProcessorEditor, public juce::Timer,
                         public juce::DragAndDropContainer {
public:
    explicit IBomTokEditor(IBomTokFXProcessor& p);
    void paint(juce::Graphics&) override;
    void resized() override;
    void mouseDown(const juce::MouseEvent&) override;
    void mouseDrag(const juce::MouseEvent&) override;
    void mouseUp(const juce::MouseEvent&) override;
    void timerCallback() override;
private:
    IBomTokFXProcessor& processor;
    juce::TextButton capture{"CAPTURE / STOP"}, exportButton{"RENDER WAV"};
    ExportDragButton dragButton;
    juce::ComboBox effect;
    juce::Label status;
    juce::File lastFile;
    int start=-1, end=-1;
    bool dragging=false, externalStarted=false;
    juce::Rectangle<int> waveArea;
    void renderSelection();
};

class IBomTokFXProcessor final : public juce::AudioProcessor
{
public:
    IBomTokFXProcessor() : juce::AudioProcessor(BusesProperties().withInput("Input", juce::AudioChannelSet::stereo(), true).withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      params(*this, nullptr, "Parameters", makeLayout()) {}
    static juce::AudioProcessorValueTreeState::ParameterLayout makeLayout() {
        std::vector<std::unique_ptr<juce::RangedAudioParameter>> p;
        p.push_back(std::make_unique<juce::AudioParameterChoice>("mode", "Effect", juce::StringArray{"Dry", "Stutter", "Throw", "Deep (lo-fi)", "Phone", "Dirt", "Chop"}, 0));
        p.push_back(std::make_unique<juce::AudioParameterFloat>("mix", "Wet Mix", 0.f, 1.f, .7f));
        p.push_back(std::make_unique<juce::AudioParameterFloat>("rate", "Rate", 1.f, 16.f, 4.f));
        p.push_back(std::make_unique<juce::AudioParameterFloat>("drive", "Drive", 1.f, 12.f, 3.f));
        return {p.begin(), p.end()};
    }
    const juce::String getName() const override { return "iBomTok FX"; }
    void prepareToPlay(double sr, int) override { sampleRate=sr; history.setSize(2, (int)(sr*3)); history.clear(); captured.setSize(2, (int)(sr*180)); captured.clear(); captureCount=0; pos=0; low[0]=low[1]=0; }
    void releaseResources() override {}
    bool isBusesLayoutSupported(const BusesLayout& b) const override { return b.getMainInputChannelSet()==b.getMainOutputChannelSet() && (b.getMainInputChannelSet()==juce::AudioChannelSet::mono() || b.getMainInputChannelSet()==juce::AudioChannelSet::stereo()); }
    void processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer&) override {
        juce::ScopedNoDenormals noDenormals;
        auto mode=(int)params.getRawParameterValue("mode")->load();
        auto mix=params.getRawParameterValue("mix")->load();
        auto rate=params.getRawParameterValue("rate")->load();
        auto drive=params.getRawParameterValue("drive")->load();
        int size=history.getNumSamples();
        double bpm=120.; if(auto* play=getPlayHead()) { juce::AudioPlayHead::CurrentPositionInfo info; if(play->getCurrentPosition(info) && info.bpm>0) bpm=info.bpm; }
        int step=juce::jlimit(1,size-1,(int)(sampleRate*60.0/bpm/rate));
        int delay=juce::jlimit(1,size-1,(int)(sampleRate*60.0/bpm*.75));
        if (capturing && captureCount + buffer.getNumSamples() <= captured.getNumSamples()) {
            for(int ch=0;ch<juce::jmin(2,buffer.getNumChannels());++ch)
                captured.copyFrom(ch,captureCount,buffer,ch,0,buffer.getNumSamples());
            if(buffer.getNumChannels()==1) captured.copyFrom(1,captureCount,buffer,0,0,buffer.getNumSamples());
            captureCount += buffer.getNumSamples();
        } else if (capturing) capturing=false;
        for(int i=0;i<buffer.getNumSamples();++i) {
            for(int ch=0;ch<buffer.getNumChannels();++ch) {
                float dry=buffer.getSample(ch,i), wet=dry;
                auto* h=history.getWritePointer(ch);
                if(mode==1) wet=h[(pos-step+(pos%step)+size)%size];
                else if(mode==2) wet=dry*.3f+h[(pos-delay+size)%size]*.7f;
                else if(mode==3) { low[ch]+=0.035f*(dry-low[ch]); wet=std::tanh(low[ch]*drive); }
                else if(mode==4) { low[ch]+=0.14f*(dry-low[ch]); wet=std::tanh((dry-low[ch])*drive); }
                else if(mode==5) wet=std::tanh(dry*drive);
                else if(mode==6) wet=((pos/step)%2==0)?dry:0.f;
                buffer.setSample(ch,i,dry*(1.f-mix)+wet*mix);
                h[pos]=dry;
            }
            pos=(pos+1)%size;
        }
    }
    juce::AudioProcessorEditor* createEditor() override { return new IBomTokEditor(*this); }
    bool hasEditor() const override { return true; }
    double getTailLengthSeconds() const override { return 2.; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override { return {}; }
    void changeProgramName(int,const juce::String&) override {}
    void getStateInformation(juce::MemoryBlock& m) override { auto xml=params.copyState().createXml(); copyXmlToBinary(*xml,m); }
    void setStateInformation(const void* d,int n) override { auto xml=getXmlFromBinary(d,n); if(xml) params.replaceState(juce::ValueTree::fromXml(*xml)); }
public:
    void toggleCapture() { capturing = !capturing; if (capturing) { captured.clear(); captureCount=0; } }
    bool isCapturing() const { return capturing; }
    int getCapturedCount() const { return captureCount; }
    double getCaptureRate() const { return sampleRate; }
    juce::AudioBuffer<float> copyCapture() const {
        juce::AudioBuffer<float> result(2, juce::jmax(1,captureCount));
        result.clear();
        for(int ch=0;ch<2;++ch) result.copyFrom(ch,0,captured,ch,0,captureCount);
        return result;
    }
private:
    juce::AudioBuffer<float> captured;
    bool capturing=false;
    int captureCount=0;
    juce::AudioProcessorValueTreeState params;
    juce::AudioBuffer<float> history;
    double sampleRate=44100.; int pos=0; float low[2]={0,0};
};

IBomTokEditor::IBomTokEditor(IBomTokFXProcessor& p) : juce::AudioProcessorEditor(p), processor(p) {
    setSize(720,420);
    addAndMakeVisible(capture); addAndMakeVisible(exportButton); addAndMakeVisible(dragButton);
    addAndMakeVisible(effect); addAndMakeVisible(status);
    const char* names[]={"Backverb","StutterVox","ThrowVox","DeepVox","HighVox","Chop","Dirt","Phone","Doubler","Tape Stop"};
    for(int i=0;i<10;++i) effect.addItem(names[i],i+1);
    effect.setSelectedId(2);
    effect.onChange=[this]{if(start>=0 && end>=0) renderSelection();};
    capture.onClick=[this]{processor.toggleCapture(); status.setText(processor.isCapturing()?"Recording vocal...":"Capture stopped",juce::dontSendNotification);};
    exportButton.onClick=[this]{renderSelection();};
    dragButton.onClick=[this]{status.setText("Drag this button to FL Studio Playlist",juce::dontSendNotification);};
    status.setText("1. Capture  2. Paint a word  3. Drag WAV to Playlist",juce::dontSendNotification);
    startTimerHz(12);
}
void IBomTokEditor::resized() {
    auto r=getLocalBounds().reduced(22);
    r.removeFromTop(52);
    auto row=r.removeFromTop(42);
    capture.setBounds(row.removeFromLeft(145)); row.removeFromLeft(8);
    effect.setBounds(row.removeFromLeft(125)); row.removeFromLeft(8);
    exportButton.setBounds(row.removeFromLeft(110)); row.removeFromLeft(8);
    dragButton.setBounds(row.removeFromLeft(185));
    r.removeFromTop(16); waveArea=r.removeFromTop(215);
    r.removeFromTop(10); status.setBounds(r.removeFromTop(32));
}
void IBomTokEditor::paint(juce::Graphics& g) {
    g.fillAll(juce::Colour(0xff111321));
    g.setColour(juce::Colours::white); g.setFont(juce::Font(30.f,juce::Font::bold));
    g.drawText("iBomTok FX",22,12,getWidth()-44,42,juce::Justification::centredLeft);
    g.setColour(juce::Colour(0xff242a3d));g.fillRoundedRectangle(waveArea.toFloat(),12.f);
    int count=processor.getCapturedCount();
    if(count<=0) {g.setColour(juce::Colours::lightgrey);g.drawText("Play the vocal while CAPTURE is active",waveArea,juce::Justification::centred);return;}
    auto data=processor.copyCapture();
    int width=waveArea.getWidth(), mid=waveArea.getCentreY();
    g.setColour(juce::Colour(0xff60d9ed));
    for(int x=0;x<width;++x){
        int a=(int)((double)x/width*count), b=juce::jmin(count,(int)((double)(x+1)/width*count));
        float peak=0; for(int j=a;j<b;j+=juce::jmax(1,(b-a)/8)) peak=juce::jmax(peak,std::abs(data.getSample(0,j)));
        int h=juce::jlimit(1,110,(int)(peak*115));
        g.drawVerticalLine(waveArea.getX()+x,(float)(mid-h),(float)(mid+h));
    }
    if(start>=0 && end>=0){
        int a=juce::jmin(start,end), b=juce::jmax(start,end);
        g.setColour(juce::Colour(0x6656e6a5));
        g.fillRect(waveArea.getX()+a,waveArea.getY(),juce::jmax(1,b-a),waveArea.getHeight());
    }
}
void IBomTokEditor::mouseDown(const juce::MouseEvent& e) {
    if(waveArea.contains(e.getPosition())) { start=juce::jlimit(0,waveArea.getWidth()-1,e.x-waveArea.getX());end=start;dragging=true;repaint(); }
}
void IBomTokEditor::mouseDrag(const juce::MouseEvent& e) {
    if(dragging) {end=juce::jlimit(0,waveArea.getWidth()-1,e.x-waveArea.getX());repaint();}
}
void IBomTokEditor::mouseUp(const juce::MouseEvent&) { if(dragging) { dragging=false; renderSelection(); } }
void IBomTokEditor::timerCallback() { if(processor.isCapturing()) repaint(); }
void IBomTokEditor::renderSelection() {
    int n=processor.getCapturedCount();
    if(n<=0 || start<0 || end<0) {status.setText("Capture audio and paint a region first",juce::dontSendNotification);return;}
    auto source=processor.copyCapture();
    int a=(int)((double)juce::jmin(start,end)/waveArea.getWidth()*n);
    int b=(int)((double)juce::jmax(start,end)/waveArea.getWidth()*n);
    b=juce::jmin(n,juce::jmax(a+1,b));
    juce::AudioBuffer<float> rendered(2,n);rendered.clear();
    int mode=effect.getSelectedId();
    auto sr=processor.getCaptureRate();
    int repeat=juce::jmax(1,(int)(sr*.125));
    for(int ch=0;ch<2;++ch) for(int i=a;i<b;++i){
        float x=source.getSample(ch,i), y=x;
        if(mode==1) {int rev=juce::jmin(b-1,a+b-1-i);y=source.getSample(ch,rev)*(float)(i-a)/(b-a);}
        else if(mode==2) y=source.getSample(ch,a+(i-a)%repeat);
        else if(mode==3) {int d=(int)(sr*.25);y=x*.65f+(i-d>=a?source.getSample(ch,i-d)*.45f:0.f);}
        else if(mode==4) y=source.getSample(ch,a+(i-a)/2);
        else if(mode==5) y=source.getSample(ch,juce::jmin(b-1,a+(i-a)*2));
        else if(mode==6) y=((i-a)/repeat%2)?0.f:x;
        else if(mode==7) y=std::tanh(x*5.f);
        else if(mode==8) y=x-source.getSample(ch,juce::jmax(a,i-1))*.85f;
        else if(mode==9) y=.65f*x+.35f*source.getSample(ch,juce::jmax(a,i-450));
        else if(mode==10) y=source.getSample(ch,juce::jmin(b-1,a+(int)((i-a)*(1.f-.75f*(i-a)/(b-a)))));
        rendered.setSample(ch,i,y);
    }
    auto dir=juce::File::getSpecialLocation(juce::File::tempDirectory).getChildFile("iBomTokFX_Cache");
    dir.createDirectory();
    lastFile=dir.getNonexistentChildFile("iBomTok_FX_"+effect.getText(),".wav");
    juce::WavAudioFormat wav;
    std::unique_ptr<juce::FileOutputStream> stream(lastFile.createOutputStream());
    if(!stream) {status.setText("Cannot create WAV",juce::dontSendNotification);return;}
    auto* writer=wav.createWriterFor(stream.get(),sr,2,24,{},0);
    if(!writer) {status.setText("WAV writer error",juce::dontSendNotification);return;}
    stream.release();
    std::unique_ptr<juce::AudioFormatWriter> owned(writer);
    owned->writeFromAudioSampleBuffer(rendered,0,n);owned.reset();
    status.setText("Ready: drag WAV directly to FL Studio Playlist",juce::dontSendNotification);
    dragButton.dragHandler=[this](const juce::MouseEvent& e) {
        if(externalStarted || e.getDistanceFromDragStart()<7 || !lastFile.existsAsFile()) return;
        externalStarted=true;
        juce::DragAndDropContainer::performExternalDragDropOfFiles(
            juce::StringArray{lastFile.getFullPathName()},false,&dragButton,
            [safe=juce::Component::SafePointer<IBomTokEditor>(this)]{if(safe) safe->externalStarted=false;});
    };
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new IBomTokFXProcessor(); }
