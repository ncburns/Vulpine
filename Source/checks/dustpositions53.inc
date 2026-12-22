{
    Vector expected=p.pose;
    for(int start:{stage==0?30:stage==1?106:202,stage==0?78:stage==1?191:237}){
        reset(0,TFC_CLASS_DEMOMAN,start);b.current_team=1;v.team=2;v.flags=FL_ONGROUND;
        watch[0]={};traps[0]={};
        b.current_weapon.iId=TF_WEAPON_PL;b.current_weapon.iClip=6;
        check(vulpine::profiles::defenseItem(&b,&item),"refresh original flag observation");
        if((wp(start)-item.v.origin).Length()>2900){
            // Beyond the guard assignment radius. Still compare approach paths.
            auto& trial=watch[0].place;trial.item=&item;trial.origin=item.v.origin;
            traps[0].base=item.v.origin-Vector(0,0,3);
            check(pickPosition(&b,trial),"Dustbowl long path to post");
        }else check(guardOther(&b),"Dustbowl guard accepts fresh drop");
        check((watch[0].place.pose-expected).Length()<.05f,"Dustbowl repeatable starting post");
    }
}
