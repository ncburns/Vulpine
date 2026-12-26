// SPDX-License-Identifier: GPL-2.0-or-later
// Use a new test name for every BSP, irrespective of local FWP installs.
if(!std::strcmp(argv[2],"--auto-guns")){
    using namespace vulpine::ai;
    int total=0,kept=0,turns=0;
    bot_t red{},blue{};red.current_team=1;blue.current_team=0;
    for(int k=3;k<argc;k++){
        resetName("bare"+std::to_string(k));
        bsp=readAll(argv[k]);VulpineMapStart();assert(VulpineAutomatic());
        std::vector<int> lanes;
        for(auto& node:generated.nodes)lanes.push_back(node.inbound);
        int before=cached;VulpineMapStart();assert(VulpineAutomatic() && cached==before+1);
        assert(int(lanes.size())==num_waypoints);
        int present=0,aimed=0;
        const int phases=generated.staged?int(generated.objectives.size()):1;
        for(int s=0;s<phases;s++){
            VulpineSetStage(s,false);
            if(phases==3 && VulpineAttacker()==0)assert(VulpineThreeCapPhase()==s);
            else if(phases!=3)assert(VulpineThreeCapPhase()<0);
            for(int i=0;i<num_waypoints;i++){
                auto& node=generated.nodes[i];
                assert(node.inbound==lanes[i]);
                if(!(node.flags&vulpine::sentry) || node.side==0 ||
                   (node.phase>=0 && node.phase!=s) || (node.phase==-1 && s))continue;
                ++present;
                assert(!redLane(&blue,i));
                const int lane=redLane(&red,i);
                assert(VulpinePost(i,1)==bool(lane));
                if(!lane)continue;
                int j=std::abs(lane)-1;
                assert(j>=0 && j<num_waypoints);
                Vector axis=sentryLine(&red,i,Vector(0,0,0)).Normalize();
                bool turned=turnSentry(&red,i);
                Vector facing=axis*(turned?1.f:-1.f);
                Vector base=waypoints[i].origin+axis*64.f;
                Vector to=waypoints[j].origin-base;to.z=0;
                assert(to.Length()>75 && DotProduct(to.Normalize(),facing)>.999f);
                ++aimed;turns+=turned;
            }
        }
        total+=present;kept+=aimed;
        std::cout<<argv[k]<<" "<<aimed<<"/"<<present<<std::endl;
    }
    std::cout<<"Auto posts "<<kept<<"/"<<total<<" with approach, "<<turns<<" half turns and "<<kept-turns<<" native."<<std::endl;
    return 0;
}
