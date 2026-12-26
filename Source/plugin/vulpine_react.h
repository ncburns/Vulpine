// SPDX-License-Identifier: GPL-2.0-or-later
// Included in namespace vulpine::ai.
struct StepAway {
    edict_t* player=nullptr;
    float spawn=0,stamp=0,until=0,last=0,health=-1,armor=0;
    int side=1;
    Vector dest{0,0,0};
};
inline StepAway steps[32]{};
// Applied after the job has aimed. A stationary shot victim should not
// wait for a second hit before breaking a long line of sight.
inline bool afterHit(bot_t* b){
    auto& v=b->pEdict->v;auto& s=steps[b-bots];const auto& m=state[b-bots];
    const float t=b->f_think_time;
    if(!tactics(b) || v.health<=0 || v.playerclass==TFC_CLASS_CIVILIAN)return false;
    if(s.player!=b->pEdict || s.spawn!=b->last_spawn_time || t<s.last){
        s=StepAway{};s.player=b->pEdict;s.spawn=b->last_spawn_time;
    }
    const bool newHit=(b->f_injured_time>s.stamp && b->f_injured_time>b->last_spawn_time &&
                       b->f_injured_time+.30f>=t) ||
                      (s.health>0 && t<s.last+.32f && (v.health<s.health || v.armorvalue<s.armor));
    s.health=v.health;s.armor=v.armorvalue;s.stamp=b->f_injured_time;s.last=t;
    // In the low Dustbowl opening, one backward dodge puts the
    // charged rifle behind the lintel. Finish the visible gate shot
    // before reacting to chip damage. Projectile dodges remain active.
    if(!b->current_team && v.playerclass==TFC_CLASS_SNIPER &&
       gateTime::clock.map==gateTime::Dust && gateTime::clock.stage==0 &&
       (v.origin-Vector(-2258,2368,-420)).Length()<96.f){
        const auto& r=charges[b-bots];
        if(heldGateShot(b,r) && r.start>=0 && t-r.start>=chargeSeconds &&
           t-r.lastVisible<=.12f && t<=assembly.release+2.5f){
            s.until=0;return false;
        }
    }
    bool locked=false;
    if(b->currentJob>=0 && b->currentJob<JOB_BUFFER_MAX){
        int j=b->jobType[b->currentJob];
        locked=(j==JOB_BUILD_SENTRY || j==JOB_BUILD_TELEPORT || j==JOB_BUILD_DISPENSER ||
                j==JOB_DETPACK_WAYPOINT) && b->job[b->currentJob].phase>0;
    }
    if(!grounded(b) || v.waterlevel || v.movetype==MOVETYPE_FLY || locked || m.mode!=Free ||
       b->nadePrimed || v.button&(IN_USE|IN_JUMP) || (v.flags&FL_FROZEN) ||
       (b->bot_has_flag && std::hypot(b->f_move_speed,b->f_side_speed)>30)){
        s.until=0;return false;
    }
    Vector here=standing(v);
    if(t>=s.until && newHit && v.velocity.Length2D()<54){
        const float yaw=v.v_angle.y*.01745329252f;
        Vector threat=v.origin+Vector(std::cos(yaw),std::sin(yaw),0)*650;
        if(b->enemy.ptr && !b->enemy.ptr->free && b->enemy.f_lastSeen+.8f>=t)
            threat=b->enemy.lastLocation;
        Vector out=here-threat;out.z=0;
        if(out.Length2D()<1)out=Vector(-1,0,0);
        out=out.Normalize();
        Vector side(-out.y*s.side,out.x*s.side,0);
        float best=0;
        for(Vector dir:{side,side*(-1.f),(out+side).Normalize(),(out-side).Normalize(),out,out*(-1.f)}){
            for(float step:{112.f,70.f,38.f}){
                Vector p=here+dir*step;
                if(!walkway(b,here,p))continue;
                TraceResult tr{};
                g_engfuncs.pfnTraceHull(here+Vector(0,0,2),p+Vector(0,0,2),0,1,b->pEdict,&tr);
                if(tr.fStartSolid || tr.fAllSolid || tr.flFraction<1)continue;
                float score=step-std::fabs(DotProduct(dir,out))*31.f;
                if(!clear(threat+Vector(0,0,20),p+Vector(0,0,10)))score+=170;
                if(b->bot_has_flag && indexOK(b->goto_wp)){
                    Vector toward=wp(b->goto_wp)-here;toward.z=0;
                    float progress=DotProduct(toward.Normalize(),dir);
                    if(progress<-.05f)continue;
                    score+=progress*125;
                }
                if(score>best){best=score;s.dest=p;}
                break;
            }
        }
        if(best>0){s.side=-s.side;s.until=t+.53f;}
    }
    if(s.until<=t)return false;
    float left=(s.dest-here).Length2D();
    if(left<13 || !walkway(b,here,s.dest)){s.until=0;return false;}
    b->f_pause_time=0;b->f_duck_time=0;b->f_bunnyHopTime=t+.26f;
    v.button&=~(IN_DUCK|IN_FORWARD|IN_BACK|IN_MOVELEFT|IN_MOVERIGHT);
    steer(b,s.dest,std::min(b->f_max_speed,std::clamp(left*5.f,105.f,320.f)),false);
    return true;
}
