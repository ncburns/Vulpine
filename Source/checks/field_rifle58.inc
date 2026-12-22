// SPDX-License-Identifier: GPL-2.0-or-later
// Off-graph on both teams. Exercise long and unmarked shots, owner and
// color recognition, no map profile, a wall, allies and reused slots.
{
    const auto base=world.pStringBase;
    world.pStringBase="lane5\0building_sentrygun";
    auto def=weapon_defs[TF_WEAPON_SNIPERRIFLE];
    weapon_defs[TF_WEAPON_SNIPERRIFLE].iAmmo1=3;
    for(int tm:{0,1}){
        setup(TFC_CLASS_SNIPER,0,tm);b.current_wp=-1;
        max_teams=4;
        v.health=100;v.view_ofs.z=28;
        b.current_weapon.iId=TF_WEAPON_SNIPERRIFLE;b.m_rgAmmo[3]=25;
        edict_t owner{},turret{};
        owner.v.flags=FL_CLIENT;owner.v.team=2-tm;
        turret.v.classname=6;turret.v.owner=&owner;turret.v.health=165;
        gunEnt=boxGun=&turret;
        auto locate=[&](Vector pos){
            turret.v.origin=pos;turret.v.absmin=pos-Vector(16,16,20);
            turret.v.absmax=pos+Vector(16,16,20);
            forwardDir=(pos-v.origin-v.view_ofs).Normalize();
        };
        locate(Vector(4711,-772,56));
        // No usable map profile or waypoint. An owner can be the only
        // source of team information. Test all nine standard classes and the Civilian.
        for(int cls:{TFC_CLASS_SCOUT,TFC_CLASS_SNIPER,TFC_CLASS_SOLDIER,TFC_CLASS_DEMOMAN,
                     TFC_CLASS_MEDIC,TFC_CLASS_HWGUY,TFC_CLASS_PYRO,TFC_CLASS_SPY,TFC_CLASS_ENGINEER,TFC_CLASS_CIVILIAN}){
            v.playerclass=cls;Vector aim;
            check(visibleSentry(&b,aim)==&turret,"unmarked sentry awareness across classes");
            const Vector here=v.origin, original=turret.v.origin;
            v.origin=Vector(0,0,0);locate(Vector(414,0,38));
            flat=false;spyScene=2;
            check(visibleSentry(&b,aim)==&turret && aim.z>38,"use exposed top of a partially screened SG");
            spyScene=0;flat=true;v.origin=here;locate(original);
            shut=true;
            check(!visibleSentry(&b,aim),"occluded gun is not a sighting");shut=false;
            team_allies[tm]|=1<<(1-tm);
            check(!visibleSentry(&b,aim),"ignore allied guns");team_allies[tm]&=~(1<<(1-tm));
        }
        v.playerclass=TFC_CLASS_SNIPER;
        gunLocks[0]={};charges[0]={};
        shut=true;check(!sightGun(&b),"no acquisition through a wall");shut=false;
        check(!tactics(&b) && sightGun(&b),"human-built unmarked sentry beyond old cutoff");
        trackGun(&b);forwardDir=(look-v.origin-v.view_ofs).Normalize();
        check(alignedGun(&b,look),"release ray reaches distant actual gun");
        team_allies[tm]|=1<<(1-tm);
        check(!sightGun(&b),"exclude declared ally sentries");
        team_allies[tm]&=~(1<<(1-tm));
        owner.v.team=tm+1;check(!sightGun(&b),"friendly placement rejected");
        owner.v.team=2-tm;owner.v.flags=FL_FAKECLIENT;
        locate(Vector(590,651,229));
        check(sightGun(&b),"new bot-built sentry away from waypoints");
        turret.serialnumber++;shut=true;
        check(!sightGun(&b),"no stale gun when an entity slot is reused");shut=false;
        turret.v.owner=nullptr;turret.v.team=2-tm;
        check(sightGun(&b),"no builder needed for team-identified gun");
        turret.v.health=0;check(!sightGun(&b),"discard destroyed gun");
        turret.v.health=180;turret.v.team=0;turret.v.owner=nullptr;
        check(!sightGun(&b),"unknown team is not a target");
        turret.v.team=2-tm;forwardDir=-forwardDir;
        check(!sightGun(&b),"no tracking through the back of the head");
        forwardDir=-forwardDir;
        b.m_rgAmmo[3]=0;b.current_weapon.iAmmo1=0;
        check(!sightGun(&b),"empty rifle does not freeze the sniper");
        b.m_rgAmmo[3]=14;
        b.jobType[0]=JOB_AVOID_AREA_DAMAGE;b.job[0].object=nullptr;
        check(sightGun(&b),"empty danger job cannot suppress a clear shot");
        boxGun=gunEnt=nullptr;gunLocks[0]={};charges[0]={};max_teams=2;
    }
    weapon_defs[TF_WEAPON_SNIPERRIFLE]=def;
    world.pStringBase=base;
}
