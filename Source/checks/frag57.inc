// SPDX-License-Identifier: GPL-2.0-or-later
// The input speeds are fixture values, not captured TFC data.
{
    auto &model=spyFrags[0];
    check(model.time>=0 && model.player==b.pEdict,"observe own released frag");
    const float oldTime=b.f_think_time;
    const auto oldGun=tower.v.origin;
    Vector eye=v.origin+v.view_ofs;
    auto hitCheck=[&](Vector point,float speed,float g,float bias,float lift){
        Toss shot;
        check(sentryArc(&b,&tower,eye,point,shot),"find viable anti-gun arc");
        Vector d=shot.aim-eye;
        float pitch=std::atan2(d.z,d.Length2D())+bias;
        float flight=(point-eye).Length2D()/(speed*std::cos(pitch));
        float height=eye.z+lift+speed*std::sin(pitch)*flight-.5f*g*flight*flight;
        check(std::fabs(height-point.z-4)<1.25f,"frag reaches gun height at target plane");
        check(shot.release>flight+.07f && shot.release<flight+.14f,"sufficient flight time before fuse");
    };
    const float g=fragGravity();
    for(auto p:{oldGun,eye+Vector(305,0,73),eye+Vector(315,0,-88)})
        hitCheck(p,632.456f,g*.81f,.32175f,-v.view_ofs.z);
    Toss far;
    check(!sentryArc(&b,&tower,eye,eye+Vector(650,0,0),far),"reject short default arc before priming");
    // An observed slower frag with reduced gravity and a lower origin.
    const float pitch=model.elevation+.045f,dt=.045f;
    edict_t grenade{};
    auto& gv=grenade.v;gv.gravity=.83f;
    Vector initial=Vector(490*std::cos(pitch),0,490*std::sin(pitch));
    gv.origin=eye+initial*dt-Vector(0,0,6+.5f*g*.83f*dt*dt);
    gv.velocity=initial-Vector(0,0,g*.83f*dt);
    spyFragEnt=&grenade;gv.owner=&other;b.f_think_time+=dt;
    sampleFrag(&b);check(!model.samples,"another player's frag is ignored");
    gv.owner=b.pEdict;gv.flags=FL_ONGROUND;sampleFrag(&b);
    check(!model.samples,"grounded grenade cannot calibrate a toss");
    gv.flags=0;sampleFrag(&b);
    check(model.samples==1 && std::fabs(model.speed-490)<1 && std::fabs(model.height+6)<.1f,
          "owned flying frag measured from the throw");
    hitCheck(eye+Vector(302,0,10),490,g*.83f,.045f,-6);
    check(!sentryArc(&b,&tower,eye,oldGun,far),"move nearer for a slower measured frag");
    spyFragEnt=nullptr;
    Ambush plan{};Move test{};test.team=tm;test.stage=stage;test.player=b.pEdict;
    command.clear();
    {
        const bool oldFlat=flat;
        auto before=v;flat=true;v.origin=Vector(0,0,36.125f);tower.v.origin=Vector(416,0,46);
        check(planAmbush(&b,test,plan),"choose a reachable closer post on an open floor");
        check((plan.post-v.origin).Length()>16 && (plan.post-oldGun).Length2D()<400,
              "alternate post closes distance before a second throw");
        check(spyRun(&b,test,plan) && command.empty() && !test.held,"walk before priming");
        v.origin=plan.post;v.velocity=Vector(0,0,0);
        forwardDir=Vector(1,0,0);
        check(spyRun(&b,test,plan) && !test.held,"take aim from the new post");
        forwardDir=(look-v.origin-v.view_ofs).Normalize();
        check(spyRun(&b,test,plan) && test.held && command=="+gren1","prime at the closer post");
        b.f_think_time=plan.release+.01f;
        check(spyRun(&b,test,plan) && !test.held && command=="-gren1","release from measured post");
        v=before;flat=oldFlat;command.clear();
    }
    model={};b.f_think_time=oldTime;tower.v.origin=oldGun;
    forwardDir=(tower.v.origin-eye).Normalize();
    if(!tm)std::cout<<"Spy frag "<<stage+1<<" tested flat, high, low, measured slower and out of range."<<std::endl;
}
