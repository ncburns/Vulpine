// SPDX-License-Identifier: GPL-2.0-or-later
#include "vulpine_flights.h"
#include "vulpine_launch_memory.h"
struct LaunchMark {
    Vector floor,post,goal; // standing centers
    float angle,start,delay;
    int pipes;
};
inline const LaunchMark marks[]={
    {{1152,2000,-28},{861,1769,-28},{2368,1696,-156},20,16,.075f,2},
    {{-112,-2424,-92},{-124,-2760,-92},{-1632,-1864,-92},5,32,.060f,3},
    {{432,-773,36},{90,-763,36},{544,768,36},0,36,.055f,3},
    {{-1932,-53,84},{-1866,-391,84},{0,1632,4},0,20,.080f,2},
    {{-2640,2240,-1944},{-2445.6f,1955,-1944},{-1184,2416,-1656},0,36,.060f,2}
};
inline int launchMark(int cap){
    if(!indexOK(cap))return -1;
    if(intakeLanes() && cap==3 && (wp(cap)-marks[4].goal).Length()<8)return 4;
    if(intakeGraph() && cap==5 && (wp(cap)-marks[3].goal).Length()<32)return 3;
    if(gateTime::clock.map==gateTime::Dust)
        for(int i=0;i<3;++i)if((wp(cap)-marks[i].goal).Length()<48)return i;
    return -1;
}
inline Vector lineTo(Vector p,Vector z,float turn){
    Vector axis=z-p;axis.z=0;axis=axis.Normalize();
    float angle=turn*.017453293f;
    return Vector(axis.x*cosf(angle)-axis.y*sinf(angle),axis.x*sinf(angle)+axis.y*cosf(angle),0);
}
inline bool measuredArc(bot_t* b,const Launch& x,Vector correction=Vector(0,0,0)){
    static_assert(sizeof(marks)/sizeof(marks[0])==sizeof(calibratedPaths)/sizeof(calibratedPaths[0]));
    if(x.preset<0 || x.preset>=int(sizeof(marks)/sizeof(marks[0])) || std::fabs(launchGravity(b)-800)>35)return false;
    const auto& path=calibratedPaths[x.preset];
    const auto& mark=marks[x.preset];
    Vector from=x.floor+Vector(0,0,3);
    for(int i=0;i<=16;++i){
        auto s=path.samples[i];
        Vector next=mark.floor+Vector(s[0],s[1],s[2])+(x.floor-mark.floor)*(1.f-i/16.f);
        // The recorded flight transitions to a crouch on ascent. Keep
        // the standing hull below the ceiling on its way back down.
        // The side-tunnel line starts two degrees farther from the
        // inside corner. Curve back toward the pad after that corner.
        if(x.preset==1)next.y-=3.f*std::min(i,16-i);
        if(x.preset<3)next.z=std::min(next.z,281.f);
        // The last sample is already touching the pad. Stop the sweep
        // above its raised trim. Validate the objective floor separately.
        if(i==16)next.z=std::max(next.z,mark.goal.z+26.f);
        // The recorded two-pipe flight grazed the edge of the scoring
        // area. Sweep the carrier's turn towards pad centre on descent
        // using the previously verified final approach above the trim.
        if(x.preset==0 && i>=12){
            const float turn=std::min((i-11)*.25f,1.f);
            next=next+Vector(32,-33,2.6f)*turn;
            if(i==14)next=mark.floor+Vector(1155.1f,-219.9f,3.f);
            if(i==15)next=mark.floor+Vector(1183.8f,-258.8f,-56.3f);
            if(i==16)next=mark.goal+Vector(-8,12,26);
        }
        // Human runners can take a straighter line. Check that departure
        // too, converging back into the surveyed descent above the pad.
        if(i<12)next=next+correction*((next-x.floor).Length2D()*(1.f-i/12.f));
        if(rotorSpan(b,from,next) || VulpineHazard(next) || !hullFree(b->pEdict,from,next))return false;
        from=next;
    }
    return true;
}
inline bool runSpace(bot_t* b,const Launch& x){
    Vector entry=x.floor-x.dir*runway(x);
    return !jumpRoom(b,x.floor) && jumpHeadroom(b,x.floor) && firingWalk(b,x.floor,entry) &&
        walkway(b,x.floor,x.floor+x.dir*std::max(57.f,x.takeoff+18.f)) && !VulpineHazard(entry-Vector(0,0,36));
}
inline bool markedLane(bot_t* b,int home,int cap,int k,Launch& x){
    const auto& m=marks[k];const auto& curve=calibratedPaths[k];
    Vector normal;
    if(!terrain(b,m.floor,x.floor,normal) || normal.z<.992f || (m.floor-x.floor).Length()>5 ||
       !terrain(b,m.post,x.post,normal) || normal.z<.992f || (m.post-x.post).Length()>5)return false;
    x.home=home;x.cap=cap;x.goal=m.goal;x.preset=k;x.count=m.pipes;
    x.dir=lineTo(x.floor,x.goal,m.angle);x.center=x.floor-Vector(0,0,32);
    x.takeoff=m.start;x.delay=m.delay;x.duration=curve.elapsed;x.peak=curve.peak;
    x.offset=m.start+320*m.delay;
    x.node=postEntry(b,x.floor-x.dir*(runway(x)-6));x.via=postEntry(b,x.post);
    if(!indexOK(x.node) || !indexOK(x.via) || !route(home,x.node,0) || !route(x.node,cap,0) ||
       !route(b->current_wp,x.via,0) || !runSpace(b,x) ||
       !clear(x.post-Vector(0,0,6),x.center+Vector(0,0,6)) || !launchProtected(b,x))return false;
    auto record=launchMemory::find(launchMemory::key(cap,x.node,x.count));
    // Revisit a marked site after its penalty expires. A stopped carrier
    // or a lost fight must not permanently retire a measured launch.
    if(record && record->retry>b->f_think_time)return false;
    Vector dest;
    if(!terrain(b,x.goal,dest,normal) || normal.z<.87f || std::fabs(dest.z-m.goal.z)>25)return false;
    return measuredArc(b,x);
}
// Reject trajectories requiring more acceleration than the launch can
// deliver or more braking than air steering can remove before touchdown.
// Estimate an envelope, not an in-game win probability.
inline bool predictArc(bot_t* b,Launch& x,float speed,int jitter){
    float g=launchGravity(b);
    if(g<200 || g>1700)return false;
    float dt=x.delay+jitter*.011f;
    float depth=x.takeoff+dt*speed;
    float height=36.f+dt*(268.f-.5f*g*dt);
    float radial=std::hypot(depth,height);
    float impulse=x.count*std::clamp(960.f-3.2f*radial,360.f,860.f);
    float horiz=speed+impulse*depth/radial;
    float up=268.f-g*dt+impulse*height/radial;
    Vector from=x.floor+x.dir*depth+Vector(0,0,height-36);
    float rise=x.goal.z-from.z;
    float peak=up*up/(2*g);
    if(peak<rise+32 || peak>2100)return false;
    float duration=(up+sqrtf(up*up-2*g*rise))/g;
    float range=(x.goal-from).Length2D();
    float decel=std::clamp(speed*2.6f,440.f,950.f);
    float brake=std::clamp((horiz-speed*.55f)/decel,0.f,duration);
    float shortest=brake*(horiz-.5f*decel*brake)+(duration-brake)*speed*.55f;
    if(duration>4.8f || range+55<shortest || range>horiz*duration*.94f)return false;
    x.peak=peak+height-36;x.duration=duration;x.offset=depth;
    // More distance is covered while rising than while braking.
    float bow=std::clamp((horiz*duration-range)*.19f,0.f,range*.21f);
    x.bow=x.dir*bow;
    return arcClear(b,from,x.goal,peak,x.bow);
}
inline bool launchArc(bot_t* b,Launch& x,float speed){
    if(x.preset>=0)return measuredArc(b,x);
    return predictArc(b,x,speed,0);
}
inline bool chooseImpulse(bot_t* b,Launch& x){
    const float range=(x.goal-x.floor).Length2D();
    if(range<395 || range>2800 || std::fabs(x.goal.z-x.floor.z)>452)return false;
    float best=1e8f;
    for(int count:{2,3}){
        auto* prior=launchMemory::find(launchMemory::key(x.cap,x.node,count));
        float cost=launchMemory::penalty(prior,b->f_think_time);
        if(cost>5000 || (prior && prior->miss>=prior->good+4))continue;
        for(float start:{36.f,56.f,20.f,79.f}){
            Launch y=x;y.count=count;
            int bias=prior?std::clamp(prior->early-prior->late,-2,2):0;
            y.takeoff=start+3.f*bias;y.delay=(start>50?.045f:.067f)-.004f*bias;
            if(!predictArc(b,y,285,0) || !walkway(b,y.floor,y.floor+y.dir*(y.takeoff+18.f)))continue;
            Launch probe=y;
            int passes=1;
            passes+=predictArc(b,probe,240,-1);
            passes+=predictArc(b,probe,320,1);
            if(passes<2)continue;
            float rank=cost+240*(3-passes)+65*(count-2)+40*y.duration+std::fabs(start-36);
            if(rank>=best)continue;
            y.cost=best=rank;x=y;
        }
    }
    return best<1e8f;
}
inline bool prepareLane(bot_t* b,int id,int cap,Launch& x,int approach=-1){
    Vector normal;
    if(!terrain(b,wp(id),x.floor,normal) || std::fabs(x.floor.z-wp(id).z)>14 || normal.z<.992f)return false;
    x.node=approach>=0?approach:id;x.cap=cap;x.goal=wp(cap);x.dir=lineTo(x.floor,x.goal,0);x.center=x.floor-Vector(0,0,32);
    if(!runSpace(b,x))return false;
    Vector side(-x.dir.y,x.dir.x,0);
    for(float turn:{0.f,3.14159265f,.48f,-.48f,2.66f,3.62f,.89f,-.89f,2.25f,4.03f}){
        float across=345.f*std::cos(turn),back=345.f*std::sin(turn);
        Vector post,n;
        if(!terrain(b,x.floor+side*across-x.dir*back,post,n) || n.z<.998f ||
           std::fabs(post.z-x.floor.z)>2 || !floorLane(b,post-Vector(0,0,36),x.floor-Vector(0,0,36),false) ||
           !clear(post-Vector(0,0,6),x.center+Vector(0,0,6)) ||
           !firingWalk(b,post,x.floor) || bounceCost(b,post-Vector(0,0,36),x.center)>2)continue;
        x.via=postEntry(b,post);x.post=post;
        if(x.via<0 || !route(b->current_wp,x.via,0) || !launchProtected(b,x))continue;
        return chooseImpulse(b,x);
    }
    return false;
}
