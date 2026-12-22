// SPDX-License-Identifier: GPL-2.0-or-later
// Turbines respawns Red four seconds into the 60-second countdown.
// Start at all twelve spawn origins, not just at the defender's cap.
const auto original=b;
const auto originalRun=run;
const auto originalFields=dv;
const auto originalLook=look;
const auto originalClock=gateTime::clock;
constexpr int nearest[]={383,380,380,384,384,384,385,385,385,381,381,381};
float minimumLead=60.f;
for(int spawn=0;spawn<12;++spawn)for(int lane=0;lane<2;++lane){
    b=original;dv=originalFields;run=originalRun;order={};command.clear();
    gateTime::clock=originalClock;
    b.current_wp=nearest[spawn];b.f_max_speed=1000;
    run.spawn=b.last_spawn_time=104.f;run.last=b.f_think_time=104.4f;
    dv.origin=Vector(400+(spawn/3)*192,-2272-(spawn%3)*152,-1815.875f);
    dv.velocity=Vector(0,0,0);dv.maxspeed=280;dv.v_angle.y=90;
    run.mode=Free;
    planPack(&b,run);
    check(run.mode==Plant && order.rampVia==299,"leave Red spawn immediately via lower ramp");
    if(order.gate!=gates+lane){
        order={};
        check(planOpening(&b,order,gates+lane) && order.gate==gates+lane,"route to alternate Turbines door");
        order.start=b.f_think_time;
    }
    const int previousCalls=navCalls;
    const float setAt=gateSetAt(160.f,460.f/389.f+.62f);
    constexpr float dt=.1f;
    // Conservative ground speed. No bunnyhopping or teleporter required.
    for(int tick=0;tick<510 && !run.held;++tick){
        b.f_think_time=104.4f+tick*dt;dv.button=0;
        if(tick==456)gateTime::message("#dustbowl_10_secs",150.f);
        check(escapeDue(&b) || drive(&b),"keep the opening assignment from spawn to the door");
        if(run.held)break;
        check(navCalls==previousCalls && !(waypoints[b.current_wp].flags&W_FL_LADDER),
              "walk the actual ramp path without a stubbed navigation step");
        // The fixture holds yaw at 90 degrees. Right is +X, forward is +Y.
        Vector wish=Vector(b.f_side_speed,b.f_move_speed,0);
        if(wish.Length2D()>215.f)wish=wish.Normalize()*215.f;
        const float speed=dv.velocity.Length2D();
        if(speed>.1f)dv.velocity=dv.velocity*std::max(0.f,1.f-4.f*dt*std::max(speed,100.f)/speed);
        if(wish.Length2D()>0){
            Vector axis=wish.Normalize();
            dv.velocity=dv.velocity+axis*std::clamp(wish.Length2D()-DotProduct(dv.velocity,axis),0.f,dt*wish.Length2D()*10.f);
        }
        Vector next,n;
        check(terrain(&b,dv.origin+dv.velocity*dt,next,n) && firingWalk(&b,dv.origin,next),
              "keep dry footing and hull clearance around the catwalk turns");
        dv.origin=next;
    }
    check(order.steady>0 && order.steady<setAt-2.f && run.held && command=="+det5" &&
          b.f_think_time>=setAt-.001f && b.f_think_time<setAt+dt+.001f,
          "arrive early but leave the Turbines detonation target unchanged");
    minimumLead=std::min(minimumLead,setAt-order.steady);
}
std::cout<<"Turbines 12 spawns x 2 doors, minimum time waiting to set "<<minimumLead<<"s.\n";
b=original;dv=originalFields;run=originalRun;order=stock;command.clear();
gateTime::clock=originalClock;look=originalLook;
