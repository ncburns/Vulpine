// SPDX-License-Identifier: GPL-2.0-or-later
{
    auto old=other;
    for(int tm:{0,1}){
        setup(TFC_CLASS_HWGUY,3,tm);world.maxClients=1;
        v.velocity=Vector(220,0,0);v.maxspeed=230;m.team=tm;m.goal=6;
        b.bot_has_flag=true;b.grenades[0]=2;
        other={};auto& mate=other.v;mate.team=tm+1;mate.health=100;
        mate.solid=SOLID_SLIDEBOX;mate.flags=FL_ONGROUND;
        mate.origin=wp(6)+Vector(0,-180,0);mate.velocity=Vector(0,200,0);
        check(!take(&b,m,3,6,HandFrag,82,true) && command.empty(),"moving teammate about to cross the landing");
        mate.team=2-tm;
        check(landingOpen(&b,wp(3),wp(6),82),"an opponent does not reserve the landing");
        mate.team=tm+1;mate.origin.z+=96;
        check(landingOpen(&b,wp(3),wp(6),82),"an upper floor is separate");
        mate.origin=wp(6);mate.velocity=Vector(0,0,0);
        check(!landingOpen(&b,wp(3),wp(6),82),"standing in a doorway");
        mate.velocity=Vector(0,200,0);
        check(take(&b,m,3,6,HandFrag,82,true),"ally clearing doorway in time");
        mate.origin=wp(6)+Vector(0,180,0);mate.velocity=Vector(0,-200,0);
        b.f_think_time=m.prime+concTime(wp(6)-v.origin)+.01f;
        if(!tm)check(!jumpRun(&b,m) && m.mode==Free && !(v.button&IN_JUMP),"Blue refuses a landing short of the pad");
        else check(jumpRun(&b,m) && m.mode==Air && m.shortOf.x<=-80 && std::fabs(m.shortOf.y)<1 &&
              m.bow.Length2D()==0,"an ally who turns back during prime gets a straight short landing");
        release(&b,m);m={};world.maxClients=0;command.clear();
    }
    other=old;
    std::cout<<"Landing clearance, late arrival, and moving teammate checks passed.\n";
}
