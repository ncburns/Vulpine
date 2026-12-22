// SPDX-License-Identifier: GPL-2.0-or-later
// Simulate a cold approach with a moving view, competing targets and a
// short obstruction. The release trace must intersect the gun before BSP.
{
    auto saved=b;auto player=v;
    const Vector prior=forwardDir;
    auto exercise=[&](int wpIndex,bool crossing){
        b.current_wp=wpIndex;v.origin=wp(wpIndex);v.flags=FL_ONGROUND;v.velocity=Vector(0,0,0);
        charges[0]={};gunLocks[0]={};hit=nullptr;boxGun=&turret;
        const Vector eye=v.origin+v.view_ofs;
        Vector axis=(turret.v.origin-eye).Normalize();
        Vector side=Vector(-axis.y,axis.x,0).Normalize();
        forwardDir=(axis*.25f+side*.97f).Normalize();
        b.enemy.ptr=&other;b.f_think_time=80;b.f_move_speed=250;b.f_side_speed=30;
        check(sightGun(&b) && b.enemy.ptr==&turret,"peripheral target overrides movement and scanning");
        trackGun(&b);
        check(!b.f_move_speed && !b.f_side_speed,"brake on the first visible frame");
        forwardDir=(look-eye).Normalize();
        check(alignedGun(&b,look),"aim ray intersects turret before pillar");
        int released=-1;
        for(int k=0;k<64;k++){
            b.f_think_time=80.f+k*.1f;
            b.enemy.ptr=&other;
            bool passing=crossing && ((k>=16 && k<=18) || (k>=49 && k<=51));
            hit=passing?&other:nullptr;
            v.button=0;
            check(sightGun(&b) && b.enemy.ptr==&turret,"hold visible sentry or last brief sighting");
            trackGun(&b);forwardDir=(look-eye).Normalize();
            rifleInput(&b,false);
            if(!(v.button&IN_ATTACK)){
                check(!passing && alignedGun(&b,look),"never fire into a crossing player or world");
                released=k;break;
            }
        }
        check(released==(crossing?52:50),"fire on first clear, fully charged frame");
        std::cout<<"Spillway rifle from "<<wpIndex<<" at "<<turret.v.origin.x<<","<<turret.v.origin.y
                 <<" first clear full release "<<released*.1f<<"s.\n";
        turret.v.health=0;
        check(!sightGun(&b),"resume other jobs on destruction");
        turret.v.health=180;boxGun=nullptr;hit=nullptr;
    };
    exercise(b.current_wp,true);
    const int id=867;
    Vector axis=wp(WaypointFindNearestAiming(wp(id)))-wp(id);axis.z=0;axis=axis.Normalize();
    Vector actual=station(id,0,axis)+axis*64;
    turret.v.origin=actual-Vector(0,0,5);
    turret.v.absmin=turret.v.origin-Vector(17,17,17);
    turret.v.absmax=turret.v.origin+Vector(17,17,17);
    boxGun=&turret;
    int from=-1;
    for(int at:{903,477,514,510,513,515,856,859}){
        v.origin=wp(at);forwardDir=(turret.v.origin-v.origin-v.view_ofs).Normalize();
        Vector spot;
        if(exposedGun(&b,&turret,spot)){
            forwardDir=(spot-v.origin-v.view_ofs).Normalize();b.enemy.ptr=&turret;
            if(alignedGun(&b,spot)){from=at;break;}
        }
    }
    check(from>=0,"shot at actual third cap engineer build position");
    exercise(from,false);
    b=saved;v=player;forwardDir=prior;
    gunLocks[0]={};charges[0]={};boxGun=nullptr;hit=nullptr;
}
