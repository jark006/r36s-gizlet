#include "production_content.hpp"

#include "game.hpp"

#include <algorithm>
#include <utility>

namespace energy_island
{
namespace
{

std::string text(const Game &game, std::string_view zh, std::string_view en)
{
    return std::string(game.chinese ? zh : en);
}

std::string place_name(const Game &game, int index)
{
    return std::string(game.chinese ? places()[index].zh : places()[index].en);
}

bool has_materials(const Game &game, int index)
{
    const auto &cost = places()[index].cost;
    for (int item = 0; item < kItemCount; ++item)
    {
        if (game.state.inventory[item] < cost[item])
        {
            return false;
        }
    }
    return true;
}

void append_materials(const Game &game, int index, std::vector<std::string> &lines)
{
    const auto &cost = places()[index].cost;
    lines.push_back(text(game, "材料核对：", "Materials to prepare:"));
    for (int item = 0; item < kItemCount; ++item)
    {
        if (cost[item] == 0)
        {
            continue;
        }
        const int held = game.state.inventory[item];
        std::string line = std::string(item_name(static_cast<Item>(item), game.chinese)) +
                           text(game, "：现有", ": have ") + std::to_string(held) +
                           text(game, "，需要", ", need ") + std::to_string(cost[item]);
        if (held < cost[item])
        {
            line += text(game, "，还缺", ", missing ") + std::to_string(cost[item] - held);
        }
        lines.push_back(std::move(line));
    }
    lines.push_back(text(game,
                         "支架与导线可在渡口或草甸的手动台制造。实际批次产出以制造面板为准。",
                         "Make braces and wire at the landing or meadow hand bench. Check the crafting panel for the current batch yield."));
}

StoryTask task(const Game &game, std::string_view id, std::string_view title_zh,
               std::string_view title_en, std::string_view status_zh,
               std::string_view status_en, int place)
{
    StoryTask result{id, text(game, title_zh, title_en), text(game, status_zh, status_en),
                     place, {}};
    return result;
}

StoryTask local_task(const Game &game, int place, std::string_view id,
                     std::string_view title_zh, std::string_view title_en,
                     std::string_view clue_zh, std::string_view clue_en,
                     std::string_view repair_zh, std::string_view repair_en)
{
    const auto &state = game.state.places[place];
    const bool ready = has_materials(game, place);
    auto result = task(game, id, title_zh, title_en,
                       state.repaired     ? "已完成"
                       : !state.discovered ? "待发现"
                       : ready             ? "可修复"
                                           : "待备料",
                       state.repaired     ? "Complete"
                       : !state.discovered ? "Find the site"
                       : ready             ? "Ready to repair"
                                           : "Prepare materials",
                       place);
    result.lines.push_back(text(game, "地点：", "Location: ") + place_name(game, place));
    if (state.repaired)
    {
        result.lines.push_back(text(game, repair_zh, repair_en));
        result.lines.push_back(text(game,
                                    "修复成果已经保留。可以回访居民留下的记录，或选择下一处地方设施。",
                                    "Your repair is preserved. Revisit the local record or choose another source to repair."));
    }
    else
    {
        result.lines.push_back(text(game, clue_zh, clue_en));
        result.lines.push_back(text(game,
                                    "靠近设施查看检查说明和修复预览，准备材料后确认安全改造。",
                                    "Approach the facility to inspect it and preview the repair. Prepare materials, then confirm the safety work."));
        append_materials(game, place, result.lines);
    }
    result.lines.push_back(text(game,
                                "三处地方设施可任意顺序修复；阅读记录和营地升级均不是修复前置。",
                                "Repair the three local sources in any order. Records and camp upgrades are optional."));
    return result;
}

} // namespace

std::array<StoryTask, 8> story_tasks(const Game &game)
{
    std::array<StoryTask, 8> result;
    result[0] = task(game, "N00_return", "回到渡口", "Return to the landing",
                     game.state.places[0].discovered ? "已抵达" : "待抵达",
                     game.state.places[0].discovered ? "Arrived" : "Find the landing", 0);
    result[0].lines.push_back(text(game,
                                   "蓝绳、晾好的工具和手动台是留给回来者的线索。砾愿意陪你观察岛上的变化。",
                                   "The blue rope, dry tools and hand bench were left for those coming home. Li will help you observe the island."));
    result[0].lines.push_back(text(game,
                                   "渡口附近有木料、石料和潮晶来源；基础采集与手动制造不需要电力。",
                                   "Wood, stone and crystal sources surround the landing. Basic gathering and hand crafting need no electricity."));
    result[0].lines.push_back(text(game,
                                   "沿路前往中央草甸，再按地标自由选择育苗场、风轮或潮闸。开场说明可在岛的记录中重看。",
                                   "Follow the path to the central meadow, then choose the garden, windmill or tide gate by its landmark. Revisit the introduction in Island records."));

    result[1] = local_task(game, 2, "N10_sun", "温室里的余光", "Light in the seedbeds",
                           "从草甸向西寻找扇形采光叶片。阳光仍在，干渠旁的苗床正在等待水回来。",
                           "Look west from the meadow for fan-shaped collector panels. Sunlight remains, but the seedbeds beside the dry channel need water.",
                           "采光器与本地缓冲已修好，渠道和苗床恢复工作。即使关闭共享出口，基础灌溉仍然运行。",
                           "The collector and local reserve are repaired. Water reaches the seedbeds, and basic irrigation remains when surplus export is off.");
    result[2] = local_task(game, 3, "N20_wind", "风可以带路", "The wind can guide us",
                           "从草甸向东北寻找三叶风轮。桥的安全锁还在，北脊徒步绕路始终可以通行。",
                           "Look northeast from the meadow for the three-bladed windmill. Its bridge has a safety lock, and the northern walking route remains available.",
                           "轮片与本地缓冲已修好，渡桥展开并锁在安全位。关闭共享出口或接驳便利不会收回这条步行路。",
                           "The blades and local reserve are repaired. The bridge is locked open safely. Disabling surplus export or transit never removes the walking route.");
    result[3] = local_task(game, 4, "N30_tide", "水位留下的答案", "Answers in the water marks",
                           "从草甸向东南寻找刻度柱与潮汐泵轮。先走湿地北侧高岸，避开深水和漏能带。",
                           "Look southeast from the meadow for the marker and tidal pump. Use the wetland's northern bank and avoid deep water and leaking energy.",
                           "潮泵与本地缓冲已修好，低水步道永久开放。勘测便利只改善晶簇发现与采集，不控制安全水道。",
                           "The pump and local reserve are repaired. The low-water path stays open. Survey supply improves crystal discovery and gathering, not waterway safety.");

    const bool truth_known = game.state.places[5].discovered ||
                             (game.state.read_records & (1u << 2)) != 0;
    result[4] = task(game, "N40_truth", "不照原样重启", "A safer way to reconnect",
                     truth_known ? "已知真相" : "待调查",
                     truth_known ? "Understood" : "Investigate", 5);
    if (truth_known)
    {
        result[4].lines.push_back(text(game,
                                       "旧中枢曾抽取过多地方储备，保护切断使网络停止。自然能源仍在；需要修好的，是每处自己的缓冲与安全运行。",
                                       "The old core drew too much local reserve, and a safety shutdown stopped the network. Natural energy remains. Each source needs its own reserve and safe operation."));
        result[4].lines.push_back(text(game,
                                       "中枢检查说明可以重看。三处地方安全改造完成后，再恢复共享协调；不要求先读全部记录。",
                                       "Revisit the core inspection. Restore all three local sources safely before reconnecting coordination. Reading every record is optional."));
    }
    else
    {
        result[4].lines.push_back(text(game,
                                       "北脊的环形中枢仍有微弱脉冲。可以提前前往检查，也可以在湿地寻找看护者留下的水位记录。",
                                       "A weak pulse remains at the northern ring-shaped core. Inspect it early, or find the keeper's water-level record in the wetland."));
        result[4].lines.push_back(text(game,
                                       "尚未修好地方设施也能安全查看中枢说明。检查不会扣材料，也不会把你困在塔边。",
                                       "You can inspect the core before repairing local sources. Inspection costs no materials and never traps you at the tower."));
    }

    const bool locals_ready = game.state.places[2].repaired && game.state.places[3].repaired &&
                              game.state.places[4].repaired;
    const bool core_repaired = game.state.places[5].repaired;
    const bool core_materials = has_materials(game, 5);
    result[5] = task(game, "N50_share", "留出余量", "Leave room for each other",
                     core_repaired ? "已完成"
                     : !locals_ready ? "待地方改造"
                     : core_materials ? "可修复"
                                      : "待备料",
                     core_repaired ? "Complete"
                     : !locals_ready ? "Restore local sources"
                     : core_materials ? "Ready to repair"
                                      : "Prepare materials",
                     5);
    if (core_repaired)
    {
        result[5].lines.push_back(text(game,
                                       "中枢协调与通信已经恢复。地方设施保留自己的安全余量，不再把一切压在同一条旧干线上。",
                                       "Core coordination and communication are restored. Local sources keep their protected reserves instead of relying on one old line."));
        result[5].lines.push_back(text(game,
                                       "到通信塔接听云岚的回应。共享便利的启停不影响已完成的安全改造与通信。",
                                       "Receive Yun Lan's reply at the tower. Surplus comforts never undo safety work or communication."));
    }
    else
    {
        result[5].lines.push_back(text(game, "地方安全改造：", "Local safety work:"));
        for (int index = 2; index <= 4; ++index)
        {
            result[5].lines.push_back(place_name(game, index) +
                                       text(game, game.state.places[index].repaired ? " · 已完成" : " · 尚未完成",
                                            game.state.places[index].repaired ? " · complete" : " · unfinished"));
        }
        result[5].lines.push_back(text(game,
                                       "三处全部修好后，在北脊中枢确认最终安全修复。缺少前置、材料不足或取消都不会扣料。",
                                       "Once all three are repaired, confirm the final safety repair at the northern core. Missing prerequisites, insufficient materials and cancellation cost nothing."));
        append_materials(game, 5, result[5].lines);
    }
    result[5].lines.push_back(text(game,
                                   "日志、营地升级和全部便利同时供能均不是中枢前置。",
                                   "Records, camp upgrades and powering every comfort are not core prerequisites."));

    result[6] = task(game, "N60_reply", "回声成为回答", "An echo becomes a reply",
                     game.state.ending_seen ? "已看完"
                     : core_repaired         ? "待接听"
                                             : "待中枢",
                     game.state.ending_seen ? "Reply read"
                     : core_repaired         ? "Receive the reply"
                                             : "Restore the core",
                     5);
    if (game.state.ending_seen)
    {
        result[6].lines.push_back(text(game,
                                       "云岚已经确认她与岛民都平安，正在准备返岛。通信塔保留回应，可以随时重看。",
                                       "Yun Lan has confirmed that she and the islanders are safe and preparing to return. Revisit her reply at the tower anytime."));
    }
    else if (core_repaired)
    {
        result[6].lines.push_back(text(game,
                                       "塔灯已经稳定，远方的声音终于可以译出。在中枢选择“接听/重看回应”，阅读两页后确认看完。",
                                       "The tower light is steady, and a distant voice can finally be heard. Choose Receive/revisit reply at the core, read both pages, then confirm the end."));
        result[6].lines.push_back(text(game,
                                       "暂时返回或保存退出不会丢失回应。重新进入仍可继续查看，已修中枢无需再投入材料。",
                                       "Leaving or saving never loses the reply. Return to read it later; the repaired core needs no further materials."));
    }
    else
    {
        result[6].lines.push_back(text(game,
                                       "通信尚未恢复。先完成三处地方安全改造和中枢修复，再接听远方回应。",
                                       "Communication is not restored yet. Repair the three local sources and the core before receiving the distant reply."));
    }

    result[7] = task(game, "N70_home", "岛仍向你敞开", "The island remains open",
                     game.state.ending_seen ? "持续开放" : "待回应",
                     game.state.ending_seen ? "Ongoing" : "Read the reply", -1);
    if (game.state.ending_seen)
    {
        result[7].lines.push_back(text(game,
                                       "故事已经结束，岛上的生活正在重新准备。云岚与岛民还在外海准备返岛，岸边等着下一次重逢。",
                                       "The story is complete, and preparations for island life continue. Yun Lan and the islanders are preparing to return from offshore, and the landing awaits their reunion."));
        result[7].lines.push_back(text(game,
                                       "回访育苗场的种子盒、风轮观风处、湿地刻度柱与朝渡口的路标，看看同一份留言在修复之后有什么不同。",
                                       "Revisit the seed box, windmill lookout, wetland marker and sign pointing home. See what the same messages mean after your repairs."));
        result[7].lines.push_back(text(game,
                                       "也可以建设渡口棚屋与压机，调整共享便利，或者沿安全路再走一遍。没有新的必做清单，也不会清除已完成成果。",
                                       "Build the landing shelter and press, adjust surplus comforts, or walk the safe paths again. There is no new mandatory checklist, and your progress remains."));
    }
    else
    {
        result[7].lines.push_back(text(game,
                                       "结尾回应确认后，探索、营地建设与可选记录继续开放。现在也可以自由回访已发现的地方。",
                                       "Exploration, camp upgrades and optional records remain available after the reply. You can already revisit any discovered place."));
    }
    return result;
}

std::vector<std::string> record_story(const Game &game, int index)
{
    if (index < 0 || index >= static_cast<int>(records().size()))
    {
        return {text(game, "记录无效", "Invalid record")};
    }
    const auto &record = records()[index];
    std::vector<std::string> lines{
        std::string(game.chinese ? record.zh : record.en),
        text(game, "原留言：\n", "Original message:\n") +
            std::string(game.chinese ? record.text_zh : record.text_en)};
    const int region = static_cast<int>(record.region);
    const bool repaired = game.state.places[region].repaired;
    const auto active = game.active_boosts();
    switch (index)
    {
    case 0:
        lines.push_back(text(game,
                             "盒盖下另压着一张护理表：护苗者记下了每块苗床的名字，撤离前也没有忘记给它们留阴凉。",
                             "A care sheet rests beneath the lid. The gardener named every seedbed and found shade for each one before leaving."));
        lines.push_back(repaired
                            ? text(game,
                                   "现在，渠水已经回到苗床边。盒里的种子仍在等护苗者回来；你修复的是它们继续生长的条件。",
                                   "Water now reaches the seedbeds. The seeds still await their gardener; your repair gives them room to grow.")
                            : text(game,
                                   "种子被妥善留下，苗床旁的水渠仍干着。修好采光器与本地缓冲，就能让这份等待有了着落。",
                                   "The seeds were left with care, but the channel remains dry. Repairing the collector and local reserve will give that waiting a purpose."));
        if (repaired)
        {
            if (!game.state.places[2].export_enabled)
            {
                lines.push_back(text(game,
                                     "育苗场当前关闭共享出口，水渠仍在运行；护苗者留下的本地余量已经受到保护。",
                                     "The garden's surplus export is off, but irrigation continues. Its local reserve is protected."));
            }
            lines.push_back(active[1]
                                ? text(game, "苗圃补给便利正在供能，附近木料恢复得更快。",
                                       "Garden regrowth is powered, helping nearby wood recover faster.")
                                : text(game, "苗圃补给便利当前未供能；基础灌溉与种子的希望仍然保留。",
                                       "Garden regrowth is not powered; basic irrigation and the seeds' promise remain."));
        }
        if (game.state.ending_seen)
        {
            lines.push_back(text(game,
                                 "云岚已经说大家平安。等护苗者返岛，她会在熟悉的苗床旁找到流动的水。",
                                 "Yun Lan has confirmed that everyone is safe. When the gardener returns, flowing water will meet her beside the familiar seedbeds."));
        }
        break;
    case 1:
        lines.push_back(text(game,
                             "工匠在铜铃柄上磨出了一道握痕。看风的时候，他也一直看着通往渡口的方向。",
                             "The chime's handle is worn smooth by the craftsperson's grip. While watching the wind, they also watched the way to the landing."));
        lines.push_back(repaired
                            ? text(game,
                                   "修好的风轮带动了轻轻的铃摆，展开的桥锁在安全位。那句“回去的路也要留着”，已经成为一条能走的路。",
                                   "The repaired windmill brings a gentle sway to the chime, and the bridge is locked open. The promise of a way home is now a path you can walk.")
                            : text(game,
                                   "铜铃还安静地挂着，轮片与桥锁等待检修。可以从北脊绕行，工匠没有让回家的路只剩一个开关。",
                                   "The chime hangs quietly while the blades and bridge lock await repair. The northern detour remains; the way home never depended on one switch."));
        if (repaired)
        {
            if (!game.state.places[3].export_enabled)
            {
                lines.push_back(text(game,
                                     "风轮当前关闭共享出口，轮片与步行桥仍保持本地安全运行。",
                                     "The windmill's surplus export is off. Its blades and walking bridge still operate safely on local power."));
            }
            lines.push_back(active[2]
                                ? text(game, "风路接驳正在供能，可往返已经发现的渡口与风轮。",
                                       "Wind transit is powered between the discovered landing and windmill.")
                                : text(game, "风路接驳当前未供能，安全步行桥与北脊绕路都还在。",
                                       "Wind transit is not powered. The safe walking bridge and northern detour remain."));
        }
        if (game.state.ending_seen)
        {
            lines.push_back(text(game,
                                 "工匠还在准备返岛。铜铃的声音会沿着桥传过去，提醒回来的人：另一岸也有人替你留了路。",
                                 "The craftsperson is preparing to return. The chime will carry across the bridge, reminding those coming home that a path was kept for them."));
        }
        break;
    case 2:
        lines.push_back(text(game,
                             "值班板的末行写着：“下一班来时，先看水，再看表。”看护者把日常检查留给了接班的人，而不是一份告别。",
                             "The duty board ends: First look at the water, then the gauge. The keeper left the next shift a daily routine, not a farewell."));
        lines.push_back(repaired
                            ? text(game,
                                   "现在泵轮缓缓转动，低水步道重新露出。旧刻度没有被擦掉，它提醒下一班为什么要先保护眼前的储备。",
                                   "The pump now turns slowly, and the low-water path has returned. The old marks remain to remind the next shift why local reserves need care.")
                            : text(game,
                                   "旧水位和现在的储备之间，留下了被中枢抽空的痕迹。先修潮泵与本地缓冲，再让安全水道恢复。",
                                   "The gap between the old mark and the present reserve shows what the core drained away. Repair the pump and local reserve to restore the safe waterway."));
        if (repaired)
        {
            if (!game.state.places[4].export_enabled)
            {
                lines.push_back(text(game,
                                     "潮闸当前关闭共享出口，泵轮与低水步道仍然受到本地保底回路保护。",
                                     "The gate's surplus export is off. The pump and low-water path remain protected by the local circuit."));
            }
            lines.push_back(active[3]
                                ? text(game, "潮闸勘测正在供能，湿地晶簇更容易发现，普通采集产量提高。",
                                       "Tidal survey is powered, making wetland crystals easier to find and improving ordinary gathering yield.")
                                : text(game, "潮闸勘测当前未供能，水道不会因此升水封闭，普通采集仍然可用。",
                                       "Tidal survey is not powered. The waterway stays safe, and ordinary gathering remains available."));
        }
        if (game.state.ending_seen)
        {
            lines.push_back(text(game,
                                 "云岚的回应让这块值班板重新有了“下一班”。看护者还未返岛，熟悉的检查方法与安全水道已经在这里等着。",
                                 "Yun Lan's reply gives the board a next shift again. The keeper has not yet returned, but the familiar routine and safe waterway are waiting."));
        }
        break;
    case 3:
        lines.push_back(text(game,
                             "路标背面留着几道不同高度的笔痕。有人扶着它写方向，有人把最后一段蓝绳系紧；每个人都想让后来者走得安心。",
                             "Marks of different heights cover the back of the sign. Someone held it while another wrote directions and tied the last blue rope. Each wanted those following to feel safe."));
        lines.push_back(game.state.ending_seen
                            ? text(game,
                                   "云岚已经确认大家平安，返岛准备正在继续。路标仍然朝着渡口，这一次，它指向即将重逢的地方。",
                                   "Yun Lan has confirmed that everyone is safe, and preparations to return continue. The sign still points to the landing, now a place for a future reunion.")
                            : text(game,
                                   "路标朝着渡口，求援脉冲却来自北脊。先用留下的手动工具修复地方设施，再恢复通信，才能听清远方的回答。",
                                   "The sign points to the landing, but the call comes from the northern ridge. Use the hand tools left behind to repair local sources and communication, then hear the distant reply."));
        if (game.state.shelter)
        {
            lines.push_back(text(game,
                                 "渡口棚屋已经搭好。回来的人能在檐下晾干工具，休息的地方也比旧便签上更踏实。",
                                 "The landing shelter is built. Those coming home will have a roof for drying tools and a welcoming place to rest."));
        }
        else
        {
            lines.push_back(text(game,
                                 "渡口的手动台和免费休息仍然可用。棚屋可以以后再建，不会阻挡修复与联系恢复。",
                                 "The landing hand bench and free rest remain available. Build a shelter whenever you wish; it is never required for repairs or restored contact."));
        }
        break;
    default:
        break;
    }
    lines.push_back(text(game,
                         "确认记入笔记/关闭；返回键返回。记录不消耗材料，也不是主线修复的前置。",
                         "Confirm records/closes; Back returns. Records cost no materials and are optional for main repairs."));
    return lines;
}

std::vector<std::string> opening_story(const Game &game)
{
    return {
        text(game, "渡口与砾", "The landing and Li"),
        text(game,
             "你是维修员林舟。离岛学艺后，回澜岛的自动求援把你带回家。回岛那天，导师云岚的声音还没有穿过沉默的网络。",
             "You are Lin Zhou, a repairer returning from training. Huilan Island's automatic call brought you home. On the day you returned, your mentor Yun Lan's voice had not reached you through the silent network."),
        text(game,
             "砾：我叫砾，是巡路机。灯不亮了，路还在。蓝绳通向救援船；我们留下工具，等回来的人。",
             "Li: I am Li, the trail guide. The lights are out, but the paths remain. Blue rope led to the rescue boat. We left tools for whoever came home."),
        text(game,
             "木料、石料与潮晶可以采集，手动台还能制造支架和导线。自然的阳光、风与潮汐仍在，失去的是设施的安全运行。",
             "Gather wood, stone and crystal; the hand bench still makes braces and wire. Sunlight, wind and tides remain. The facilities need safe operation restored."),
        text(game,
             "先到中央草甸，再自由选择育苗场、风轮或潮闸。修好三处地方的本地缓冲，最后到北脊连接中枢，听清远方回应。",
             "Reach the central meadow, then choose the garden, windmill or tide gate. Repair their local reserves before reconnecting the northern core and hearing the distant reply."),
        text(game,
             "居民留下的记录讲述他们为什么照顾这座岛，可以按自己的顺序寻找。失误保留材料和成果；没有必须先看完的对白。",
             "The records left behind tell why the islanders care for this place. Discover them in your own order. Mistakes preserve materials and progress, and dialogue never blocks repairs."),
        text(game,
             "这份说明随时可在笔记重看；确认/返回立即开始探索。",
             "Revisit this introduction in your journal. Confirm/Back leaves you free to explore.")};
}

std::vector<std::string> ending_story(const Game &game, int page)
{
    if (!game.state.places[5].repaired)
    {
        return {
            text(game, "通信尚未恢复", "Communication is not restored"),
            text(game,
                 "先修好三处地方设施与中枢。远方的回应会保留在通信塔，安全改造完成后即可查看。",
                 "Repair the three local sources and the core first. The distant reply will remain available at the tower once the safety work is complete.")};
    }
    if (page == 0)
    {
        return {
            text(game, "远方终于传来回应 · 1/2", "A reply from beyond the island · 1/2"),
            text(game,
                 "云岚：林舟，我们都平安。是我断开的旧网络；我想让它撑住一切，却忘了给每一处留下余量。",
                 "Yun Lan: Lin Zhou, we are all safe. I disconnected the old network. I wanted it to carry everything, but forgot to leave each place a reserve."),
            text(game,
                 "风暴只是让问题显出来。保护切断之后，我们沿蓝绳撤离到外海救援站，留下手动工具与能读懂的安全检查。",
                 "The storm brought the weakness to light. After the safety shutdown, we followed the blue rope to the offshore rescue station, leaving hand tools and clear safety checks behind."),
            text(game,
                 "你没有照原样把旧线接回去。你让地方先照顾好自己，再重新接住彼此。现在，岛已经有了重新生活的条件。",
                 "You did more than reconnect the old line. You let each place care for itself, then reconnect. Now the island is ready for life to return."),
            text(game,
                 "确认继续；返回暂时离开，回应仍可重看。",
                 "Confirm continues; Back leaves the reply available.")};
    }
    return {
        text(game, "岛的灯会等你回来 · 2/2", "The lights will welcome you home · 2/2"),
        text(game,
             "云岚与岛民正在准备返岛。护苗者会带着新的护理表，工匠会再看看桥锁，水闸看护者也会回来接下一班。",
             "Yun Lan and the islanders are preparing to return. The gardener will bring a new care sheet, the craftsperson will check the bridge lock, and the gate keeper will take the next shift."),
        text(game,
             "砾：这一次，灯会等我们回来。路标还朝着渡口，渠水和风铃会告诉他们，这里已经有人认真照顾过。",
             "Li: This time, the lights will be waiting. The sign still points to the landing. Water and the chime will tell everyone that someone has cared for this place."),
        text(game,
             "故事在这里结束，岛仍向你敞开。可以继续探索、回访与建设营地，调整共享便利；这些都不是另一份必须完成的清单。",
             "The story ends here, and the island remains open. Keep exploring, revisiting, improving camp and adjusting comforts. None of these is another mandatory checklist."),
        text(game,
             "确认看完；所有材料与修复成果保留，回应仍可随时重看。",
             "Confirm finishes; keep all materials and repairs, and revisit the reply anytime.")};
}

} // namespace energy_island
