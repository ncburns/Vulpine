// SPDX-License-Identifier: GPL-2.0-or-later
// Exercise the normal class decision, with the navigation call stubbed
// only after selecting the real destination on the map's waypoint graph.
{
   const auto copy=b;auto mv=run;auto pack=order;auto fields=dv;
   auto life=lives[0];auto before=watch[0];auto st=traps[0];auto orderCopy=orders[0];
   auto oldbrush=closedBrush;auto oldStep=walks[0];auto oldTurn=turns[0];
   auto oldWalk=canWalk;canWalk=true;
   const int post=damLayout?approachPad(phase+3):hatchMap?b.current_wp:std::array<int,3>{78,293,237}[phase];
   for(int attempt:{0,1,2,3,4,5,6,7,8}){
      b=copy;run=mv;order=pack;dv=fields;lives[0]=life;watch[0]=before;traps[0]=st;orders[0]=orderCopy;
      if(attempt){
         b.current_wp=post;dv.origin=wp(post);b.jobType[0]=JOB_PIPETRAP;b.currentJob=0;
         b.job[0].waypoint=post;b.goto_wp=b.lastgoto_wp=post;
         b.f_pause_time=b.f_duck_time=168;dv.flags|=FL_DUCKING;dv.origin.z-=18;dv.view_ofs.z=12;
         b.f_max_speed=1000;dv.maxspeed=280;
      }
      if(attempt==2)dv.maxspeed=140;
      if(attempt==3)b.jobType[1]=JOB_USE_TELEPORT;
      if(attempt==4)b.current_wp=-1;
      if(attempt==5)b.routeFailureTally=6;
      if(attempt==6){
          b.detpack=0;
          if(damLayout)drive(&b);else universal(&b);
          check(!order.gate && run.mode!=Plant,"no gate order with empty inventory");
          continue;
      }
      if(attempt==7){
          b.jobType[1]=JOB_AVOID_AREA_DAMAGE;
          if(damLayout)drive(&b);else universal(&b);
          check(!order.gate,"resolve immediate danger before gate duty");
          b.jobType[1]=JOB_NONE;b.f_think_time+=.1f;
      }
      if(attempt==8){
          run.mode=Plant;order.longFuse=true;order.step=ApproachPack;
          order.node=post;order.point=wp(post);run.limit=145.f;
      }
      dv.button=0;b.f_move_speed=0;
      const bool control=damLayout?drive(&b):universal(&b);
      check(control && order.gate && run.mode==Plant && currentOpening(order) &&
            run.limit==order.opening && !run.held && !b.f_pause_time,
            "opening duty wins first decision even with a cap trap or teleport queued");
      if(attempt==2){
          check(!gateEscape(&b,order,order.point),"slowdown still blocks an unsafe set");
          dv.maxspeed=280;
          check(gateEscape(&b,order,order.point),"recheck escape at restored class speed");
      }
   }
   walks[0]=oldStep;turns[0]=oldTurn;
   b=copy;run=mv;order=pack;dv=fields;lives[0]=life;watch[0]=before;traps[0]=st;orders[0]=orderCopy;
   canWalk=oldWalk;closedBrush=oldbrush;command.clear();
}
