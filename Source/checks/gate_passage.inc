// SPDX-License-Identifier: GPL-2.0-or-later
// Compare the closed and released brush with the same underlying BSP.
if(damLayout || hatchMap){
    const auto prior=closedBrush;
    const float frame=gpGlobals->frametime;
    closedBrush=nullptr;
    for(int lane=0;lane<(hatchMap?1:exitCount);++lane){
        auto* brush=hatchMap?toggles+phase:gates+lane;
        Pack p=stock;
        if(p.gate!=brush){
            p=Pack{};
            check(planOpening(&b,p,brush) && p.gate==brush,"opening has a placement for this exit");
        }
        const Vector lower=brush->v.absmin,upper=brush->v.absmax;
        const Vector center=(upper+lower)*.5f,axis=p.outward,source=p.point-Vector(0,0,33);
        const bool drop=axis.z<0;
        if(hatchMap){
            const auto original=gateTime::clock;
            auto* savedBase=world.pStringBase;
            const auto oldName=brush->v.targetname;
            std::string custom=std::string(title)+char(0)+"main_shutter";
            world.pStringBase=custom.c_str();
            brush->v.targetname=std::strlen(title)+1;
            gateTime::beginMap("alternate");
            gateTime::timing(brush,"main_shutter","32.5");
            gateTime::timing(brush,"30_second_warning","2.5");
            gateTime::think("start_round",100,brush);
            Pack customPlan{};
            check(planOpening(&b,customPlan) && customPlan.gate==brush &&
                  customPlan.opening==132.5f && DotProduct(customPlan.outward,axis)>.99f &&
                  std::fabs(customPlan.gateDelay-p.gateDelay)<.001f,
                  "exit with a custom name gets the same side and delay from its scheduled release");
            brush->v.targetname=oldName;
            world.pStringBase=savedBase;
            gateTime::clock=original;
        }
        const Vector across=drop?Vector(1,0,0):Vector(-axis.y,axis.x,0);
        const float depth=std::fabs(DotProduct(upper-center,axis));
        edict_t door=*brush;
        auto exposed=[&](Vector to,float rise,bool removed){
            const Vector padding(1,1,1),travel(0,0,rise);
            door.v.absmin=lower+travel-padding;
            door.v.absmax=upper+travel+padding;
            door.v.solid=removed?SOLID_NOT:SOLID_BSP;
            closedBrush=&door;
            const bool visible=clear(source,to);
            closedBrush=nullptr;
            return visible;
        };
        std::cout<<"Passage "<<title<<" "<<phase+1<<" exit "<<lane+1<<" site "
            <<p.point.x<<","<<p.point.y<<","<<p.point.z<<std::endl;
        for(float x:{0.f,-24.f,24.f}){
            Vector sample=center-axis*(depth+24.f)+across*x;
            sample.z=p.point.z;
            Vector blue;
            check(gateFloor(&b,sample,blue),"dry floor for the queue or hatch landing");
            Vector waiting=blue;
            if(drop)waiting.z=upper.z+36.f;
            check(!exposed(waiting,0,false),"closed gate blocks the waiting row");
            if(drop)check(clear(waiting,blue),"clear shaft to the landing");
            for(int hz:{10,20,25,30,40,60,100}){
                const float dt=gpGlobals->frametime=1.f/hz;
                const float lag=drop?dropGateLag(*brush,p.point,gateLag(phase,*brush)):p.gateDelay;
                const float motion=lag-dt;
                const float lift=damLayout?std::min(upper.z-lower.z+12.f,brush->v.speed*motion):0;
                if(drop)check(400.f*motion*motion>=waiting.z-blue.z-.1f,"fall finishes within the budget");
                if(damLayout)check(lower.z+lift>=blue.z+36.f,"lift clears standing players");
                check(exposed(blue,lift,hatchMap),"blast can reach the waiting row or landing");
            }
        }
    }
    closedBrush=prior;
    gpGlobals->frametime=frame;
}
