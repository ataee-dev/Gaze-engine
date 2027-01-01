// Editor member functions, shared selection and project history with the scene workspace.
int curveIndex=0,channel=0,keyIndex=0,stageIndex=0;
bool graphOpen=true,bones=true,recording=true;
std::string presetPath="effect.gfx",tracePath="gaze-trace.csv";
struct Snapshot {
    float time;
    double submit,gpu,resident,vram;
    int particles;
    size_t calls;
    std::vector<std::pair<std::string,double>> passes;
};
std::deque<Snapshot> trace;
void captureStats() {
    if(!recording)return;
    double rss=-1,vram=-1;
#ifdef __linux__
    std::ifstream status("/proc/self/status");
    std::string line;
    while(std::getline(status,line))if(line.starts_with("VmRSS:")) {
        rss=std::stod(line.substr(6))/1024.;
        break;
    }
#endif
    if(glfwGetCurrentContext() && glfwExtensionSupported("GL_NVX_gpu_memory_info")) {
        GLint total=0,free=0;
        glGetIntegerv(0x9048,&total);
        glGetIntegerv(0x9049,&free);
        if(total>0 && free<=total)vram=(total-free)/1024.;
    }
    trace.push_back({t,stats.cpuMs,stats.gpuMs,rss,vram,stats.particles,stats.draws,stats.passTimes});
    if(trace.size()>600)trace.pop_front();
}
void profiler() {
    panel("##recording",0,T+2,L,H-T-B-4,true);
    title("PERFORMANCE");
    TextWrapped("%s",reinterpret_cast<const char*>(glGetString(GL_RENDERER)));
    Separator();
    Checkbox("Record frames",&recording);
    if(button("Clear"))trace.clear();
    SameLine();
    Text("%zu / 600",trace.size());
    if(!trace.empty()) {
        auto &sample=trace.back();
        TextColored(mint,"CPU    %.2f ms",sample.submit);
        if(sample.gpu>=0)Text("GL     %.2f ms",sample.gpu);else faint("GL   no sample");
        if(sample.resident>=0)Text("RSS    %.1f MiB",sample.resident);else faint("RSS   unavailable");
        if(sample.vram>=0)Text("VRAM*  %.1f MiB",sample.vram);else faint("VRAM   unavailable");
        Text("Particles   %d",sample.particles);
        Text("Volumes     %d",stats.volumes);
        Text("Draws       %zu",sample.calls);
        std::vector<float> ms;
        for(auto &s:trace)ms.push_back(float(s.submit));
        PlotHistogram("##submit",ms.data(),int(ms.size()),0,"CPU submit",0,FLT_MAX,{-1,92});
        std::sort(ms.begin(),ms.end());
        for(int q:{50,95,99})Text("p%d   %.2f ms",q,ms[(q*ms.size()+99)/100-1]);
    }
    Separator();
    int preset=p.shots.front().camera.graphics.quality+1;
    SetNextItemWidth(-1);
    if(Combo("##profile",&preset,"Default\0Low\0Medium\0High\0Ultra\0Cinematic\0")){
        mark();
        for(auto &s:p.shots)s.camera.graphics.quality=preset-1;
        lastTime=-1;
    }
    faint("All shots");
    SetNextItemWidth(-1);
    InputText("##trace",&tracePath);
    if(button("Export CSV",true,-1)) {
        if(fs::exists(tracePath))throw std::runtime_error("Choose a new trace filename");
        std::ostringstream csv;
        csv<<"frame,timeline_s,cpu_submit_ms,gl_last_ms,rss_mib,device_used_mib,particles,draws,pass,pass_submit_ms\n";
        size_t i=0;
        for(auto &s:trace) {
            for(auto &[name,cost]:s.passes)
                csv<<i<<','<<s.time<<','<<s.submit<<','<<s.gpu<<','<<s.resident<<','<<s.vram<<','
                   <<s.particles<<','<<s.calls<<",\""<<name<<"\","<<cost<<'\n';
            ++i;
        }
        writeText(tracePath,csv.str());
        rt.log("Saved "+tracePath);
    }
    End();
    panel("##costs",W-R,T+2,R,H-T-B-4,true);
    title("FRAME GRAPH");
    faint("CPU submission  /  milliseconds");
    if(!trace.empty()) {
        auto passes=trace.back().passes;
        std::stable_sort(passes.begin(),passes.end(),[](auto &a,auto &b){return a.second>b.second;});
        for(auto &[name,cost]:passes) {
            Text("%s",name.c_str());
            SameLine(R-93);
            TextColored(mint,"%.3f",cost);
            ProgressBar(float(cost/std::max(.0001,trace.back().submit)),{-1,3},"");
        }
    }
    TextWrapped("GL is the latest completed timer query. VRAM* is device-wide on NVX. Missing samples export as -1.");
    End();
}
void curveTools() {
    static const char *names[]={"Exposure","Focus distance","Aperture","Camera shake","VFX gain","Light power",
        "Animation mix","Morph weight","Root X","Root Y","Root Z","Audio gain","Field of view"};
    panel("##curves",0,T+2,L,H-T-B-4,true);
    title("AUTOMATION");
    SetNextItemWidth(-1);
    Combo("##property",&channel,names,int(std::size(names)));
    bool fx=channel==Gain || channel==Power;
    bool model=channel>=LayerMix && channel<=RootZ;
    int count=fx?int(p.effects.size()):model?int(p.models.size()):1;
    BeginDisabled(!count || p.curves.size()>=256);
    if(button("+ New channel",true,-1)) {
        mark();
        curveIndex=int(p.curves.size());
        keyIndex=0;
        p.curves.push_back({channel,0,{{0,0,Smooth},{p.duration,1,Smooth}}});
    }
    EndDisabled();
    if(!count)TextWrapped("Add a compatible model or effect first.");
    Separator();
    for(int i=0;i<int(p.curves.size());++i) {
        PushID(i);
        if(Selectable(names[p.curves[i].channel],i==curveIndex)){curveIndex=i;keyIndex=0;}
        PopID();
    }
    End();
    panel("##keys",W-R,T+2,R,H-T-B-4,true);
    title("CURVE EDITOR");
    if(!p.curves.empty()) {
        curveIndex=std::clamp(curveIndex,0,int(p.curves.size())-1);
        auto &c=p.curves[curveIndex];
        auto before=p;
        bool edit=false;
        TextColored(mint,"%s   /   %.3f",names[c.channel],c.at(t));
        if(c.channel==Gain || c.channel==Power || (c.channel>=LayerMix && c.channel<=RootZ)) {
            bool effect=c.channel==Gain || c.channel==Power;
            auto label=[&](int i) {return effect?p.effects.at(i).name:fs::path(p.models.at(i).file).filename().string();};
            if(BeginCombo("Target",label(c.target).c_str())) {
                for(int i=0;i<int(effect?p.effects.size():p.models.size());++i) {
                    PushID(i);
                    if(Selectable(label(i).c_str(),i==c.target)){c.target=i;edit=true;}
                    PopID();
                }
                EndCombo();
            }
        }
        auto pos=GetCursorScreenPos();
        auto dl=GetWindowDrawList();
        float w=GetContentRegionAvail().x,h=147,lo=0,hi=1;
        for(auto k:c.keys){lo=std::min(lo,k.value);hi=std::max(hi,k.value);}
        auto point=[&](float x,float v){return ImVec2(pos.x+w*x/p.duration,pos.y+9+(h-18)*(hi-v)/(hi-lo));};
        dl->AddRectFilled(pos,{pos.x+w,pos.y+h},IM_COL32(13,20,29,255),5);
        for(int i=1;i<6;i++)dl->AddLine({pos.x,pos.y+h*i/6},{pos.x+w,pos.y+h*i/6},IM_COL32(45,53,66,255));
        ImVec2 prior=point(0,c.at(0));
        for(int i=1;i<=128;i++) {
            float x=p.duration*i/128;
            auto next=point(x,c.at(x));
            dl->AddLine(prior,next,GetColorU32(mint),2);
            prior=next;
        }
        keyIndex=std::clamp(keyIndex,0,int(c.keys.size())-1);
        for(int i=0;i<int(c.keys.size());i++) {
            auto &k=c.keys[i];
            dl->AddCircleFilled(point(k.time,k.value),5,i==keyIndex?IM_COL32(255,179,73,255):GetColorU32(white));
        }
        float x=point(t,0).x;
        dl->AddLine({x,pos.y},{x,pos.y+h},IM_COL32_WHITE);
        InvisibleButton("##cursor",{w,h});
        if(IsItemActive())seek((GetIO().MousePos.x-pos.x)/w*p.duration);
        if(button("+ Key at playhead") && c.keys.size()<4096) {
            c.keys.push_back({t,c.at(t),Smooth});keyIndex=int(c.keys.size())-1;edit=true;
        }
        Separator();
        auto &k=c.keys[keyIndex];
        edit|=DragFloat("Time",&k.time,1.f/p.fps,0,p.duration,"%.3f s",ImGuiSliderFlags_AlwaysClamp);
        edit|=DragFloat("Value",&k.value,.01f,-10000,10000,"%.3f",ImGuiSliderFlags_AlwaysClamp);
        edit|=Combo("Ease",&k.ease,curves);
        if(button("Delete key") && c.keys.size()>1){c.keys.erase(c.keys.begin()+keyIndex);edit=true;}
        SameLine();
        bool remove=button("Delete track");
        for(int i=0;i<int(c.keys.size());++i) {
            PushID(i);
            char label[64];
            std::snprintf(label,sizeof label,"%07.3f s     %8.3f",c.keys[i].time,c.keys[i].value);
            if(Selectable(label,i==keyIndex)){keyIndex=i;seek(c.keys[i].time);}
            PopID();
        }
        if(remove){p.curves.erase(p.curves.begin()+curveIndex);edit=true;}
        changedEdit(before,edit);
    } else TextWrapped("Select a property and add a channel to animate it.");
    End();
}
bool poseTools(Model &m,const Animation &rig) {
    auto &c=m.pose;
    bool changed=Checkbox("Compute skinning",&c.gpu);
    Checkbox("Joint overlay",&bones);
    Separator();
    title("POSE LAYER");
    if(BeginCombo("Blend",c.layer<0?"None":rig.list()[c.layer].name.c_str())) {
        if(Selectable("None",c.layer<0)){c.layer=-1;changed=true;}
        for(int i=0;i<int(rig.list().size());i++) {
            PushID(i);
            if(Selectable(rig.list()[i].name.c_str(),c.layer==i)){c.layer=i;changed=true;}
            PopID();
        }
        EndCombo();
    }
    auto joint=[&](const char *name,int &v,bool ik=false){
        if(BeginCombo(name,v<0?"None":rig.nodes()[v].c_str())) {
            if(Selectable("None",v<0)){v=-1;changed=true;}
            for(int i=0;i<int(rig.nodes().size());++i) {
                if(ik && (rig.parent(i)<0 || rig.parent(rig.parent(i))<0))continue;
                PushID(i);
                if(Selectable(rig.nodes()[i].c_str(),v==i)){v=i;changed=true;}
                PopID();
            }
            EndCombo();
        }
    };
    joint("Subtree",c.mask);
    changed|=SliderFloat("Mix",&c.blend,0,1,"%.2f",ImGuiSliderFlags_AlwaysClamp);
    joint("Root",c.root);
    if(c.root>=0)changed|=DragFloat3("Offset",&c.offset.x,.01f);
    joint("FK joint",c.fk);
    if(c.fk>=0)changed|=DragFloat3("Euler",&c.euler.x,.2f);
    if(rig.morphCount()) {
        changed|=SliderInt("Morph",&c.morph,-1,int(rig.morphCount())-1,"%d",ImGuiSliderFlags_AlwaysClamp);
        changed|=SliderFloat("Weight",&c.weight,0,1,"%.3f",ImGuiSliderFlags_AlwaysClamp);
    }
    Separator();
    title("TWO-BONE IK");
    for(int i=0;i<int(c.ik.size());i++) {
        PushID(i);
        auto &ik=c.ik[i];
        joint("Tip",ik.tip,true);
        changed|=Checkbox("Level foot",&ik.level);
        changed|=DragFloat3("Goal",&ik.target.x,.005f);
        changed|=DragFloat3("Pole",&ik.pole.x,.005f);
        changed|=SliderFloat("Influence",&ik.weight,0,1,"%.2f",ImGuiSliderFlags_AlwaysClamp);
        if(button("Remove goal")){c.ik.erase(c.ik.begin()+i--);changed=true;}
        PopID();
    }
    if(button("+ Goal") && c.ik.size()<16){c.ik.emplace_back();changed=true;}
    return changed;
}
void overlayRig(ImVec2 at,float w,float h) {
    if(!bones || tab!=7 || size_t(asset)>=frame.models.size())return;
    auto &track=map.tracks[asset];
    if(!track.animation)return;
    auto &m=frame.models[asset];
    auto &rig=*track.animation;
    auto time=[&](int clip){
        float len=rig.list().at(clip).duration;
        float v=m.sampleTime>=0?m.sampleTime:std::max(0.f,t-m.start)*m.speed;
        return m.loop && len>0?std::fmod(v,len):std::min(v,len);
    };
    std::vector<glm::mat4> joints;
    rig.sample(m.clip,time(m.clip),m.pose,m.pose.layer<0?0:time(m.pose.layer),&joints);
    auto vp=glm::perspective(glm::radians(camera.fov),w/h,.09f,1400.f)*
            glm::lookAt(camera.eye,camera.target,V(0,1,0));
    auto dl=GetWindowDrawList();
    dl->PushClipRect(at,{at.x+w,at.y+h},true);
    for(auto &a:frame.actors)if(a.enabled && a.source==map.batches.at(track.first).source) {
        auto world=glm::translate(worldOf(frame.actors,a.id),-a.pivot);
        auto project=[&](int i) {
            auto v=vp*world*joints[i][3];
            return ImVec2(at.x+.5f*w*(1+v.x/v.w),at.y+.5f*h*(1-v.y/v.w));
        };
        for(int i=0;i<int(joints.size());++i) {
            int parent=rig.parent(i);
            if(parent<0 || (vp*world*joints[i][3]).w<.09f || (vp*world*joints[parent][3]).w<.09f)continue;
            auto a=project(parent),b=project(i);
            dl->AddLine(a,b,IM_COL32(5,15,28,196),5);
            dl->AddLine(a,b,GetColorU32(mint),2);
            dl->AddCircleFilled(b,4,IM_COL32(10,21,32,235));
            dl->AddCircle(b,4,IM_COL32(255,178,73,255),12,2);
        }
        break;
    }
    dl->PopClipRect();
}
void graph(Emitter &e) {
    auto dl=GetWindowDrawList();
    auto at=GetCursorScreenPos();
    float width=GetContentRegionAvail().x,height=GetContentRegionAvail().y;
    dl->AddRectFilled(at,{at.x+width,at.y+height},IM_COL32(13,19,29,255),5);
    for(float y=at.y+10;y<at.y+height;y+=16)
        for(float x=at.x+10;x<at.x+width;x+=16)
            dl->AddCircleFilled({x,y},1,IM_COL32(43,54,68,255));
    const char *names[]={"01    SPAWN","02    INITIALIZE","03    UPDATE","04    RENDER"};
    const ImU32 colors[]={IM_COL32(58,222,186,255),IM_COL32(97,161,250,255),
                         IM_COL32(177,145,250,255),IM_COL32(249,178,97,255)};
    float step=width/4,cw=std::min(235.f,step-65),cy=at.y+height*.48f;
    float hh=std::min(55.f,height*.36f);
    auto before=p;
    bool changed=false;
    for(int i=0;i<4;i++) {
        PushID(i);
        float x=at.x+step*(i+.5f)-cw*.5f;
        dl->AddRectFilled({x,cy-hh},{x+cw,cy+hh},IM_COL32(30,40,55,255),7);
        dl->AddRect({x,cy-hh},{x+cw,cy+hh},i==stageIndex?colors[i]:IM_COL32(72,89,110,255),7,0,1.6f);
        dl->AddText(bold,14,{x+13,cy-hh+10},colors[i],names[i]);
        SetCursorScreenPos({x,cy-hh});
        if(InvisibleButton("##stage",{cw,33}))stageIndex=i;
        SetCursorScreenPos({x+12,cy-7});
        SetNextItemWidth(cw-24);
        if(i==0)changed|=SliderInt("##rate",&e.rate,1,2048,e.burst?"%d  burst":"%d  per second",ImGuiSliderFlags_AlwaysClamp);
        if(i==1)changed|=SliderFloat("##life",&e.life,.01f,12,"Life   %.2f s",ImGuiSliderFlags_AlwaysClamp);
        if(i==2)changed|=DragFloat("##gravity",&e.gravity.y,.03f,-100,100,"Gravity   %.2f",ImGuiSliderFlags_AlwaysClamp);
        if(i==3)changed|=SliderFloat("##gain",&e.gain,0,5,"Gain   %.2f",ImGuiSliderFlags_AlwaysClamp);
        if(hh>48) {
            SetCursorScreenPos({x+13,cy+26});
            if(i==0)Text("Seed   %d",e.seed);
            if(i==1)Text("Spread   %.2f",e.spread);
            if(i==2)Text("Collision    %s",e.collide?"on":"off");
            if(i==3)Text("%s",e.style?"OpenGL  /  HDR":"Mesh instances");
        }
        if(i<3) {
            float l=x+cw,r=x+step,mid=(l+r)*.5f;
            int bit=1<<i;
            auto col=(e.links&bit)?colors[i]:IM_COL32(97,96,109,255);
            if(e.links&bit)dl->AddBezierCubic({l,cy},{mid,cy-22},{mid,cy+22},{r,cy},col,2.4f);
            for(float q:{l,r})dl->AddCircleFilled({q,cy},5,col);
            SetCursorScreenPos({l+2,cy-16});
            if(InvisibleButton("##link",{r-l-4,32})){e.links^=bit;changed=true;}
            if(IsItemHovered())SetTooltip("Click to %s this connection",(e.links&bit)?"remove":"restore");
        }
        PopID();
    }
    if(e.links!=7)dl->AddText({at.x+12,at.y+height-18},IM_COL32(255,154,91,255),"Disconnected stage. Click the gap between ports to reconnect.");
    changedEdit(before,changed);
}
