// Modified for Vulpine on 2026-12-19.
// SPDX-License-Identifier: GPL-2.0-or-later
// Use solid map cover. A person, a building, or a moving gate can
// temporarily stop a trace and leave the defender exposed a moment later.
inline bool crouchHidden(Vector stand,Vector threat){
    Vector d=threat-stand;d.z=0;
    if(d.Length2D()<35)return false;
    Vector side=Vector(-d.y,d.x,0).Normalize()*15.f;
    Vector head=stand+Vector(0,0,2),feet=stand-Vector(0,0,30);
    return screenedRay(head,threat) && screenedRay(head+side,threat) &&
           screenedRay(head-side,threat) && screenedRay(feet,threat) &&
           screenedRay(feet+side,threat) && screenedRay(feet-side,threat);
}
inline void avoidCover(const bot_t* b,Placement& p){
    p.unsafe=p.hide;p.unsafeUntil=b->f_think_time+8.f;
}
inline bool exposedPost(const bot_t* b,Placement& p){
    const float now=b->f_think_time;
    if(spawnPost(b,p,p.hide) || (indexOK(p.cover) && spawnPost(b,p,wp(p.cover))))return true;
    if(now<p.scanCover)return false;
    p.scanCover=now+.36f;
    const Vector at=standing(b->pEdict->v);
    bool hit=b->f_injured_time>p.check && b->f_injured_time+.65f>now;
    bool close=(at-p.hide).Length()<39;
    if(!postView(b,p,p.hide) || ((at-p.hide).Length()<=9 && !postView(b,p,at))){
        avoidCover(b,p);return true;
    }
    auto& foe=b->enemy;
    const bool seen=foe.ptr && foe.f_lastSeen+.47f>=now &&
        !crouchHidden(p.hide,foe.lastLocation+Vector(0,0,20));
    // Never discard a protected destination because of fire received
    // on the way to it. Recheck the bot's actual stance after arrival.
    if((close && hit) || (close && p.screen && !crouchHidden(at,p.watch)) ||
       (seen && (p.screen || now>p.check+1.5f))){
        avoidCover(b,p);return true;
    }
    return false;
}
inline int defendFromCover(bot_t* b,Placement& p,int usual,int lane){
    const int tm=b->current_team,attack=1-tm;
    // The last few steps into cover are walked off graph. On damage
    // route from the actual watch, even if current_wp still points at
    // the original pipe placement or at the other end of the stairs.
    int root=b->current_wp;
    if(watchingFlag(p) && p.unsafeUntil>b->f_think_time){
        const auto from=standing(b->pEdict->v);
        float best=145.f;
        for(int i=0;i<num_waypoints;++i){
            float d=(from-wp(i)).Length();
            if(d>=best || !normal(i) || !vulpine::profiles::usable(i,tm) ||
               spawnPost(b,p,wp(i)) || !walkway(b,from,wp(i)))continue;
            root=i;best=d;
        }
    }
    const bool local=usesDamLayout();
    Vector mark=p.origin+Vector(0,0,local?20.f:p.item?22.f:0.f);
    if(watchingFlag(p))mark=watchMark(p);
    Vector threat[8];int count=0;
    auto add=[&](Vector pt){
        Vector diff=pt-mark;diff.z=0;
        if(diff.Length()<110 || count==8)return;
        for(int i=0;i<count;i++)if((threat[i]-pt).Length()<175)return;
        threat[count++]=pt;
    };
    if(b->enemy.ptr && b->enemy.f_lastSeen+.55f>b->f_think_time)add(b->enemy.lastLocation+Vector(0,0,20));
    if(local && !indexOK(lane))lane=entry(p.stage,p.origin);
    if(local && indexOK(lane))add(wp(lane)+Vector(0,0,24));
    int dest=local?active(W_FL_TFC_FLAG_GOAL):vulpine::profiles::map.defend(tm);
    if(p.item){
        // A dropped flag can be on a different lane from the cap.
        float nearest=220;
        for(int i=0;i<num_waypoints;i++)if(vulpine::profiles::usable(i,attack)){
            float d=(wp(i)-mark).Length();
            if(d<nearest && clear(wp(i),mark)){nearest=d;dest=i;}
        }
    }
    int approach=-1;float approachCost=1e8f;
    // Walk forward on the attack route and find its exposed mouth.
    for(int i=lane,n=0;n<96 && vulpine::profiles::usable(i,attack) && indexOK(dest);++n){
        Vector eye=wp(i)+Vector(0,0,24);
        float distance=(eye-mark).Length();
        float cost=std::fabs(distance-570);
        if(distance>=185 && cost<approachCost && clear(eye,mark)){approach=i;approachCost=cost;}
        if(i==dest)break;
        i=WaypointRouteFromTo(i,dest,attack);
    }
    if(approach>=0)add(wp(approach)+Vector(0,0,24));
    // Compare multiple lanes and exposed sniper decks. Retain a bounded
    // set of nearby reachable anchor points distributed around the trap.
    int best[6],posts[12][2];float risks[6],travel[12][2];
    for(int i=0;i<6;i++){best[i]=-1;risks[i]=1e8f;}
    for(int i=0;i<12;i++)for(int j=0;j<2;j++){posts[i][j]=-1;travel[i][j]=1e8f;}
    for(int i=0;i<num_waypoints;i++){
        Vector d=wp(i)-mark;float range=d.Length2D();
        if(range<138 || range>1950 || std::fabs(d.z)>315)continue;
        int arc=std::clamp(int((3.141593f+std::atan2(d.y,d.x))*1.9098593f),0,11);
        if(range>=275 && vulpine::profiles::usable(i,attack)){
            bool scope=(waypoints[i].flags&W_FL_SNIPER)!=0;
            float score=std::fabs(range-650)-(scope?310:0);
            if(score<risks[arc/2] && clear(wp(i)+Vector(0,0,24),mark)){
                best[arc/2]=i;risks[arc/2]=score;
            }
        }
        if(range>(watchingFlag(p)?watchRange+145:1050) || std::fabs(d.z)>200 || (i!=usual && !normal(i)) || !vulpine::profiles::usable(i,tm))continue;
        int run=WaypointDistanceFromTo(root,i,tm);
        if(run<0 || run>1680 || spawnPost(b,p,wp(i)))continue;
        // Give a recessed node a chance even when the two nearest
        // nodes in the same direction are in the middle of a road.
        float score=.25f*run+.64f*std::fabs(range-355);
        if(screenedRay(wp(i)-Vector(0,0,8),mark+Vector(0,0,28),nullptr,215))score-=420;
        if(score>=travel[arc][1] || !route(root,i,tm))continue;
        int slot=score<travel[arc][0]?0:1;
        if(!slot){posts[arc][1]=posts[arc][0];travel[arc][1]=travel[arc][0];}
        posts[arc][slot]=i;travel[arc][slot]=score;
    }
    for(int i:best)if(i>=0)add(wp(i)+Vector(0,0,24));
    if(!count && indexOK(lane))add(wp(lane)+Vector(0,0,24));
    if(!count)return shelter(b,p,usual,lane);
    p.watch=threat[0];p.corner=p.screen=false;
    int choice=-1;float high=-1e8f;
    // Score the whole crouched silhouette from the nearest attack
    // lane and alternate approaches, including possible sniper decks.
    for(auto& group:posts)for(int i:group)if(i>=0){
        Vector a=wp(i);
        int run=WaypointDistanceFromTo(root,i,tm);
        for(int j=0;j<(tm==1?49:33);j++){
            float rad=j*.78539816f+(j>16?.39269908f:0.f);
            Vector at=a+Vector(std::cos(rad),std::sin(rad),0)*(j==0?0.f:j<=8?65.f:j<=16?120.f:j<=24?90.f:145.f);
            if(j>=33){
                const float angle=(j-33)*.392699082f;
                at=a+Vector(std::cos(angle),std::sin(angle),0)*((j&1)?38.f:178.f);
            }
            Vector stand,n;
            if(!terrain(b,at,stand,n) || std::fabs(stand.z-a.z)>14 || n.z<.9f)continue;
            float range=(stand-mark).Length2D();
            if(range<(watchingFlag(p)?165:190) || range>1030)continue;
            const bool recent=badRetreat(b,p,stand);
            Vector eye=stand-Vector(0,0,6);
            const bool masked=crouchHidden(stand,threat[0]);
            if(!masked && p.screen && p.unsafeUntil<=b->f_think_time)continue;
            const bool corner=masked && pipeCorner(stand,threat[0],mark);
            const auto view=postView(b,p,stand);
            if(!view || (!watchingFlag(p) && !corner && !clear(eye,mark)))continue;
            int hidden=int(masked);
            for(int q=1;q<count;q++)hidden+=crouchHidden(stand,threat[q]);
            // A short retreat keeps the bot alive during the crossing.
            // A completely enclosed corner wins over a single blocked ray.
            const bool safe=hidden==count;
            float score=(corner?3100.f:0.f)+(safe?1400.f:0.f)+hidden*335.f+
                (corner && cornerWall(stand,mark+Vector(0,0,28),true)?410.f:0.f)+
                (masked?2400.f:0.f)-(recent?10500.f:0.f)-
                .60f*run-.45f*std::fabs(range-330)-.45f*(stand-a).Length2D();
            if(tm==1){
                // Prefer a protected body, including both shoulders at
                // the edge of cover. Keep a working trigger sightline.
                score+=hidden*520.f+(safe?3300.f:0.f)+(masked?1700.f:0.f);
                if(masked && crouchHidden(stand,mark+Vector(0,0,28)))score+=875;
                if(masked && crouchHidden(stand+Vector(0,0,27),threat[0]))score+=580;
                if(view==StandingView)score-=520;
                if(recent)score-=11000;
            }
            if(view==StandingView)score-=175;
            if(view==LaneView)score-=1120;
            if(!masked && watchingFlag(p)){
                // If every fully screened corner loses the pickup, keep
                // a wall on the exposed shoulder instead of sitting on
                // the incoming route. A tiny crouched peek is enough.
                Vector dir=mark-stand;dir.z=0;dir=dir.Normalize();
                Vector side(-dir.y,dir.x,0);
                for(float sign:{-1.f,1.f}){
                    if(screenedRay(eye,eye+side*(sign*62)))score+=430;
                }
                if(!clear(stand-Vector(0,0,26),threat[0]))score+=335;
                score-=std::max(0.f,218.f-(stand-threat[0]).Length2D())*5.f;
            }
            if(score<=high || spawnPost(b,p,stand) || !walkway(b,a,stand) || !firingWalk(b,stand,a))continue;
            high=score;choice=i;p.hide=stand;p.screen=masked;p.corner=corner;
        }
    }
    if(p.screen && !badRetreat(b,p,p.hide))return choice;
    // Sparse graphs may have no normal node in the shortlist behind a
    // wall. Check the wider lateral search before accepting open ground.
    const auto hide=p.hide;
    const Vector front=p.watch;
    const bool screen=p.screen,corner=p.corner;
    int alt=shelter(b,p,usual,lane);
    if(choice<0 || (alt>=0 && !badRetreat(b,p,p.hide) && (p.screen || badRetreat(b,p,hide))))return alt;
    // Sparse stairs may have just one connected exit. Probe a wider
    // shoulder off that same exit before sending the guard back into fire.
    if(watchingFlag(p) && badRetreat(b,p,hide)){
        p.watch=front;
        for(int radius:{150,125,185})for(int n=0;n<16;++n){
            float angle=n*.39269908f;
            Vector to=hide+Vector(std::cos(angle),std::sin(angle),0)*radius,at,normal;
            if(!terrain(b,to,at,normal) || normal.z<.8f || !postView(b,p,at) ||
               spawnPost(b,p,at) || !walkway(b,wp(choice),at) || !firingWalk(b,at,wp(choice)))continue;
            p.hide=at;p.screen=crouchHidden(at,front);p.corner=p.screen && pipeCorner(at,front,mark);
            return choice;
        }
    }
    p.hide=hide;p.watch=front;p.screen=screen;p.corner=corner;
    return choice;
}
