// SPDX-License-Identifier: GPL-2.0-or-later
// Opt-in entity collision in front of the world trace. Compare the actual
// ray against the box, never return an unconditional hit on a sightline.
static edict_t *boxGun=nullptr,*secondGun=nullptr;
static edict_t* closedBrush=nullptr;
void UTIL_TraceLine(const Vector& a,const Vector& b,IGNORE_MONSTERS mode,edict_t* ignore,TraceResult* tr){
    traceWorld58(a,b,mode,ignore,tr);
    // BSP doors still block world-only traces that skip players.
    if(tr->pHit || tr->fAllSolid || tr->fStartSolid)return;
    auto traceBox=[&](edict_t* solid){
        if(!solid || solid==ignore || solid->free)return;
        float first=0,last=1;
        for(int i=0;i<3;i++){
            const float delta=b[i]-a[i];
            const float low=solid->v.absmin[i]+1.f-a[i],high=solid->v.absmax[i]-1.f-a[i];
            if(std::fabs(delta)<.0001f){
                if(low>0 || high<0)return;
                continue;
            }
            first=std::max(first,std::min(low/delta,high/delta));
            last=std::min(last,std::max(low/delta,high/delta));
            if(first>last)return;
        }
        if(first<tr->flFraction){
            tr->flFraction=first;tr->pHit=solid;tr->vecEndPos=a+(b-a)*first;
        }
    };
    if(closedBrush && closedBrush->v.solid==SOLID_BSP)traceBox(closedBrush);
    if(mode!=ignore_monsters){traceBox(boxGun);traceBox(secondGun);}
}
