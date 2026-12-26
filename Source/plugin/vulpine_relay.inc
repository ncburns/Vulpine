// SPDX-License-Identifier: GPL-2.0-or-later
// Included by vulpine_nav.cpp. Trace a one-way sequence of scoring triggers.
// A cap can fire a manager that returns the next flag several seconds later.
// Neither trigger names nor goal numbers need to follow a numbering convention.
static Relay relayPlan(const Space& s) {
    std::map<string,int> teams;
    std::map<string,bool> switched;
    std::map<string,vector<const Entity*>> named;
    std::map<int,vector<const Entity*>> items;
    for(const auto& e:s.ents){
        const string name=e.value("targetname"), cls=e.value("classname");
        if(cls=="info_tf_teamset")switched[e.value("target")]=true;
        if(!name.empty()){
            named[name].push_back(&e);
            if(cls=="info_tf_teamcheck")teams[name]=e.number("team_no")-1;
        }
        if((cls=="item_tfgoal" || cls=="item_tfgoal_timer") && e.number("goal_no")>0)
            items[e.number("goal_no")].push_back(&e);
    }
    if(items.empty())return {};
    auto team=[&](const Entity& e){
        auto check=teams.find(e.value("teamcheck"));
        return check!=teams.end()?check->second:e.number("team_no")-1;
    };
    struct Pad {
        int item,side,number; Vec at; string signal;
        int returned=0,restored=0;
        bool reset=false;
        Box extent{};
        int alternate=0;
        string otherSignal{};
        vector<TeamChange> controls{};
    };
    vector<Pad> pads;
    for(const auto& e:s.ents){
        const auto cls=e.value("classname");
        if(cls!="i_t_g" && cls!="info_tfgoal")continue;
        int id=e.number("items_allowed");
        if(id<=0)id=e.number("axhitme");
        if(!items.count(id) || items[id].size()!=1)continue;
        int m=e.brush();
        Vec point;
        if(m>0){
            if(m>=int(s.models.size()))continue;
            point=s.models[m].middle();
        }else if(!e.position(point))continue;
        const auto sig=e.value("target");
        // A recovery volume under the map merely sends a lost flag back.
        // It cannot be a second scoring destination for that same item.
        if(e.number("return_item_no")==id && sig.empty() && !e.number("restore_goal_no") &&
           !e.number("increase_team") && !e.number("increase_team1") && !e.number("increase_team2") &&
           !e.number("frags") && !has(e.value("netname"),"Cap"))continue;
        if(!(e.number("increase_team") || e.number("increase_team1") || e.number("increase_team2") ||
             e.number("frags") || has(e.value("netname"),"Cap") || (m>0 && !sig.empty()) ||
             e.number("return_item_no") || e.number("restore_goal_no")))continue;
        const auto& flag=*items[id][0];
        const int side=team(e)>=0?team(e):team(flag);
        if(side>1)return {};
        Pad pad{id,side,e.number("goal_no"),point,sig};
        pad.extent=m>0?s.models[m]:Box{point,point};
        // An immediate relay may be in front of the manager that actually
        // thinks on the server. Only follow unambiguous relay targets.
        for(int n=0;n<8 && named.count(pad.signal);++n){
            const auto& links=named[pad.signal];
            if(links.size()!=1 || links.front()->value("classname")!="trigger_relay")break;
            pad.signal=links.front()->value("target");
        }
        pad.reset=(e.number("goal_result")&32)!=0;
        pad.returned=e.number("return_item_no");
        pad.restored=e.number("restore_goal_no");
        // Follow manager outputs and relay targets, including delayed ones.
        // Skip ambiguous fan-out and rounds with a new forced spawn.
        vector<string> q;
        auto enqueue=[&](const string& t){
            if(q.size()<64 && !t.empty() && named.count(t) && std::find(q.begin(),q.end(),t)==q.end())
                q.push_back(t);
        };
        enqueue(sig);
        for(size_t j=0;j<q.size();++j){
            for(const auto* out:named[q[j]]){
                const auto type=out->value("classname");
                if(type=="multi_manager"){
                    for(const auto& kv:out->kv){
                        auto field=kv.first.substr(0,kv.first.find('#'));
                        if(field=="targetname" || field=="classname" || field=="origin" || field=="spawnflags")continue;
                        enqueue(field);
                    }
                }else if(type=="trigger_relay")enqueue(out->value("target"));
                else if(type=="info_tf_teamset" && !out->value("target").empty()){
                    if(pad.controls.size()>=64)return {};
                    pad.controls.push_back({out->value("target"),out->number("team_no")-1});
                }else if(type=="info_tfgoal" || type=="i_t_g"){
                    const int next=out->number("return_item_no");
                    if(next>0 && items.count(next)){
                        if(pad.returned>0 && pad.returned!=next)return {};
                        pad.returned=next;
                    }
                    if(out->number("restore_goal_no")>0)pad.restored=out->number("restore_goal_no");
                    if(out->number("goal_result")&32)pad.reset=true; // TFGR_FORCE_RESPAWN
                    enqueue(out->value("target"));
                }
            }
        }
        // A single capture zone can be tiled with several trigger brushes.
        // Join only contiguous rectangles with identical scoring behavior.
        // Separated destinations for the same flag remain ambiguous.
        for(size_t j=0;j<pads.size();){
            const Pad& other=pads[j];
            const Box a=pad.extent,b=other.extent;
            bool horizontal=a.lo.y==b.lo.y && a.hi.y==b.hi.y &&
                a.lo.x<=b.hi.x+1 && b.lo.x<=a.hi.x+1;
            bool vertical=a.lo.x==b.lo.x && a.hi.x==b.hi.x &&
                a.lo.y<=b.hi.y+1 && b.lo.y<=a.hi.y+1;
            if(pad.item!=other.item || pad.side!=other.side || pad.number!=other.number ||
               pad.signal!=other.signal || pad.returned!=other.returned || pad.restored!=other.restored ||
               pad.reset!=other.reset || a.lo.z!=b.lo.z || a.hi.z!=b.hi.z ||
               (!horizontal && !vertical)){++j;continue;}
            pad.extent={{std::min(a.lo.x,b.lo.x),std::min(a.lo.y,b.lo.y),a.lo.z},
                        {std::max(a.hi.x,b.hi.x),std::max(a.hi.y,b.hi.y),a.hi.z}};
            pad.at=pad.extent.middle();
            pads.erase(pads.begin()+j);
            j=0;
        }
        if(pads.size()>=32)return {};
        pads.push_back(pad);
    }
    // Two independent sets of items can describe one physical course.
    // Collapse them only on an explicitly switched role, with a one-to-one
    // match of every pickup, capture volume, and successor. A pair of
    // simultaneous CTF flags or two intersecting routes is not a relay.
    if(!switched.empty() && pads.size()>=4 && !(pads.size()%2)){
        vector<Pad> paired;
        std::map<int,int> primary,following;
        bool coherent=true;
        for(const auto& a:pads){
            if(!following.emplace(a.item,a.returned).second){coherent=false;break;}
            if(primary.count(a.item))continue;
            const auto& first=*items[a.item][0];
            const string role=first.value("teamcheck");
            Vec u;
            if(!switched.count(role) || !teams.count(role) || a.side!=teams[role] ||
               a.returned<=0 || !first.position(u)){coherent=false;break;}
            const Pad* match=nullptr;
            for(const auto& b:pads){
                if(a.item==b.item || a.side!=b.side || a.reset!=b.reset ||
                   length(a.at-b.at)>48 || b.returned<=0)continue;
                const auto& second=*items[b.item][0];
                Vec v;
                if(second.value("teamcheck")!=role || !second.position(v) || length(u-v)>96)continue;
                if(match || primary.count(b.item)){coherent=false;break;}
                match=&b;
            }
            if(!coherent || !match){coherent=false;break;}
            const auto& base=a.item<match->item?a:*match;
            const auto& alt=a.item<match->item?*match:a;
            primary[a.item]=primary[match->item]=base.item;
            paired.push_back(base);
            paired.back().alternate=alt.item;
            paired.back().otherSignal=alt.signal;
        }
        if(coherent && paired.size()*2==pads.size()){
            for(auto& p:paired){
                const int other=following[p.alternate];
                if(!primary.count(p.returned) || !primary.count(other) ||
                   primary[p.returned]!=primary[other])return {};
                p.returned=primary[p.returned];
            }
            pads.swap(paired);
        }
    }
    const int count=int(pads.size());
    if(count<2)return {};
    int side=-1;
    for(const auto& p:pads)if(p.side>=0){
        if(side>=0 && p.side!=side)return {};
        side=p.side;
    }
    // A shared flag can be moved between stands by the map. In that case
    // require an explicit link to the newly enabled scoring trigger.
    bool reuse=true;
    for(const auto& p:pads)if(p.item!=pads.front().item)reuse=false;
    vector<int> next(count,-1),incoming(count);
    vector<Vec> stands(count);
    for(int i=0;i<count;++i){
        if(!items[pads[i].item][0]->position(stands[i]))return {};
        for(int j=0;j<i;++j){
            if(!reuse && pads[i].item==pads[j].item)return {};
            for(const auto* name:{&pads[i].signal,&pads[i].otherSignal})
                if(!name->empty() && (*name==pads[j].signal || *name==pads[j].otherSignal))return {};
        }
    }
    for(int i=0;i<count;++i){
        const auto& p=pads[i];
        // Include explicit end-of-round returns while finding the first
        // stand. Cutting a forced reset here could rotate a cycle and
        // disguise a mid-course team reset as the last capture.
        if(p.reset && !(reuse?p.restored:p.returned))continue;
        int candidate=-1;
        for(int j=0;j<count;++j){
            if(i==j)continue;
            Vec d=stands[j]-p.at;
            const bool linked=reuse ? p.restored>0 && p.restored==pads[j].number :
                p.returned>0 ? p.returned==pads[j].item :
                xy(d)<=384 && std::abs(d.z)<=144;
            if(!linked)continue;
            if(candidate>=0)return {};
            candidate=j;
        }
        if(candidate<0)continue;
        // A confirmed return_item_no can activate a distant flag stand.
        // Proximity is evidence only when there is no explicit link.
        if(++incoming[candidate]>1)return {};
        next[i]=candidate;
    }
    int start=-1;
    for(int i=0;i<count;++i)if(!incoming[i]){
        if(start>=0)return {};
        start=i;
    }
    // A final return to the first flag can close a cycle. Prefer the
    // unique flag initially in play. Otherwise accept only one remote
    // return among local handoffs. Never choose by entity or ID order.
    if(start<0 && !reuse){
        int active=0,remote=0,first=-1,wrap=-1;
        for(int i=0;i<count;++i){
            if(items[pads[i].item][0]->number("goal_state")!=3){++active;first=i;}
            if(next[i]<0)return {};
            const Vec delta=stands[next[i]]-pads[i].at;
            if(xy(delta)>512 || std::abs(delta.z)>192){++remote;wrap=next[i];}
        }
        // An initially hidden flag may be issued by the startup manager.
        // Follow only actual trigger_auto outputs, ignoring timer labels.
        vector<string> startup;
        auto add=[&](const string& name){
            if(!name.empty() && named.count(name) && startup.size()<64 &&
               std::find(startup.begin(),startup.end(),name)==startup.end())startup.push_back(name);
        };
        for(const auto& e:s.ents)if(e.value("classname")=="trigger_auto")add(e.value("target"));
        int issued=-1;
        for(size_t k=0;k<startup.size();++k)for(const auto* e:named[startup[k]]){
            const auto type=e->value("classname");
            if(type=="multi_manager"){
                for(const auto& kv:e->kv)if(kv.first!="targetname" && kv.first!="classname" &&
                    kv.first!="origin" && kv.first!="spawnflags")add(kv.first.substr(0,kv.first.find('#')));
            }else if(type=="trigger_relay")add(e->value("target"));
            else if(type=="i_t_g" || type=="info_tfgoal"){
                int id=e->number("return_item_no");
                if(id>0)for(int i=0;i<count;++i)if(pads[i].item==id || pads[i].alternate==id){
                    if(issued>=0 && issued!=i)return {};
                    issued=i;
                }
                add(e->value("target"));
            }
        }
        start=issued>=0?issued:active==1?first:remote==1?wrap:-1;
        if(start<0)return {};
        for(int& link:next)if(link==start)link=-1;
    }
    Relay legs;
    for(int i=start;i>=0 && int(legs.size())<count;i=next[i]){
        const auto& p=pads[i];
        // A forced spawn is a real stage boundary only when the manager
        // explicitly issues the next flag on the same attacking role.
        // Keep spawn recognition separate from continuous handoffs.
        const bool respawn=p.reset && next[i]>=0;
        if(respawn){
            const auto role=items[p.item][0]->value("teamcheck");
            if(reuse || !p.returned || !switched.count(role) ||
               role!=items[pads[next[i]].item][0]->value("teamcheck"))return {};
        }
        Vec home=reuse && !legs.empty()?legs.back().pad:stands[i];
        if(length(p.at-home)<100)return {};
        legs.push_back({p.item,side<0?0:side,home,p.at,p.signal,items[p.item][0]->value("targetname"),
                        p.alternate,p.otherSignal,p.alternate?items[p.alternate][0]->value("targetname"):"",respawn,p.controls});
    }
    if(int(legs.size())!=count)return {};
    return legs;
}
Relay readRelay(const Byte* data,size_t bytes,SpawnRooms* rooms,Switches* switches,std::vector<Hazard>* liquids,std::vector<Hazard>* banks) {
    Space s;
    if(rooms)*rooms={};
    if(switches)switches->clear();
    if(liquids)liquids->clear();
    if(banks)banks->clear();
    if(!s.parse(data,bytes))return {};
    if(liquids)for(const auto& box:s.acids)liquids->push_back({box.lo,box.hi});
    if(banks && s.water.size()<=256)
        for(const auto& box:s.water)banks->push_back({box.lo,box.hi});
    if(rooms)*rooms=spawnRooms(s);
    if(switches)*switches=std::move(s.switches);
    return relayPlan(s);
}
