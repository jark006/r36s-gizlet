#include "scene_pose.hpp"
#include <cmath>
#include <cstdio>
#include <numbers>
#include <stdexcept>
using namespace energy_island;
int checks{};
void check(bool condition, const char *message)
{
    ++checks;
    if (!condition) { throw std::runtime_error(message); }
}
int main()
{
    constexpr float turn = 2 * std::numbers::pi_v<float>;
    for (const float start : {0.0f,5.0f,29.9f,80.0f,10000.0f})
    {
        Game game; game.new_game(); game.state.inventory.fill(100);
        for (auto &place : game.state.places) { place.discovered=true; }
        game.state.player=places()[3].position;
        game.state.player.y=game.ground_height(game.state.player.x,game.state.player.z);
        game.state.last_safe=3; game.state.game_seconds=start; game.panel=Panel::Facility;
        check(game.perform({CommandType::Repair,3}),"风轮合法修复");
        const auto snapshot=game.encode_snapshot();
        check(std::abs(std::remainder(facility_rotor_angle(game,3)+0.45f,turn))<0.0001f,
              "任意世界相位下待反馈保持坏角");
        for(int frame=0;frame<20;++frame) { game.update({},0.05f); }
        check(game.encode_snapshot()==snapshot && facility_restore_progress(game,3)==0,
              "面板等待不改变任何持久事实或归位");
        gizlet::Input back;back.pressed_mask=back.held_mask=gizlet::button_bit(gizlet::Button::B);
        game.update(back,0.05f);
        float previous=facility_rotor_angle(game,3);
        for(int frame=0;frame<26;++frame)
        {
            game.update({},0.05f);
            const float current=facility_rotor_angle(game,3);
            check(std::abs(std::remainder(current-previous,turn))<0.25f,
                  "风轮跨2pi相位与归位终点没有角度突变");
            previous=current;
        }
        check(facility_restore_progress(game,3)==1 && game.repair_flash==0,
              "一次归位完整收敛");
        const auto saved=game.encode_snapshot();
        Game loaded;check(loaded.restore_snapshot(saved)==LoadStatus::Ok,"风轮合法档可读");
        check(facility_rotor_angle(loaded,3)==facility_rotor_angle(game,3) &&
              facility_restore_progress(loaded,3)==1,"读档直接正常活动不重播归位");
        loaded.motion={1,1,1,1,1,1};
        const auto pose=character_pose(loaded);
        check(loaded.restore_snapshot("invalid") == LoadStatus::Corrupt &&
              character_pose(loaded).left_arm==pose.left_arm,
              "无效档不清空现有表现或权威世界");
    }
    Game game;game.new_game();game.state.places[3].repaired=true;
    game.state.places[4].repaired=true;
    bool found=false;float maximum_rise=0;gizlet::Input move;move.move_x=1;
    for(int iz=-280;iz<=280 && !found;++iz)
    {
        for(int ix=-400;ix<=400 && !found;++ix)
        {
            const float x=ix*0.2f,z=iz*0.2f;
            const float low=game.ground_height(x,z);
            if(!on_island(x+0.16f,z) || low<0.3f) { continue; }
            const float rise=game.ground_height(x+0.16f,z)-low;
            maximum_rise=std::max(maximum_rise,rise);
            if(rise<=0.148f) { continue; }
            game.state.player={x,low,z};game.panel=Panel::None;game.state.camera_yaw=0;
            game.motion.gait=1;game.walk_phase=0.7f;
            const auto before=game.state.player;
            for(int frame=0;frame<5;++frame) { game.update(move,0.05f); }
            check(distance_xz(game.state.player,before)<0.00001f && game.motion.gait==0 &&
                  game.walk_phase==0.7f,"真实陡坡阻挡时步态收势不原地走路");
            found=true;
            std::printf("blocked=(%.3f,%.3f)\n",x,z);
        }
    }
    game.new_game();game.motion.gait=0.4f;game.walk_phase=0.7f;
    const auto no_step=game.state.player;game.update(move,0);
    check(distance_xz(game.state.player,no_step)==0 && game.motion.gait==0.4f && game.walk_phase==0.7f,
          "零步长输入不推进位置或姿势");
    std::printf("{\"checks\":%d,\"passed\":true,\"wind_phases\":5,"
                "\"slope_fixture_found\":%s,\"maximum_sampled_rise\":%.6f,\"cpu_only\":true}\n",
                checks,found?"true":"false",maximum_rise);
}
