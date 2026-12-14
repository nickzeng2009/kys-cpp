#include "Event.h"
#include "Audio.h"
#include "BattleMap.h"
#include "BattleScene.h"
#include "BattleSceneHades.h"
#include "BattleSceneRTS.h"
#include "BattleSceneSekiro.h"
#include "Font.h"
#include "GameUtil.h"
#include "GrpIdxFile.h"
#include "MainScene.h"
#include "Menu.h"
#include "PotConv.h"
#include "Save.h"
#include "ScriptCifa.h"
#include "SubScene.h"
#include "Talk.h"
#include "TextureManager.h"
#include "UIShop.h"
#include "filefunc.h"
#include "strfunc.h"

Event::Event()
{
    loadEventData();
    talk_box_ = std::make_shared<RunNode>();
    talk_box_up_ = std::make_shared<Talk>();
    talk_box_down_ = std::make_shared<Talk>();
    talk_box_->addChild(talk_box_up_);
    talk_box_->addChild(talk_box_down_, 0, 400);
    menu2_ = std::make_shared<MenuText>();
    menu2_->setStrings({ "確認", "取消" });
    menu2_->setPosition(400, 300);
    menu2_->setFontSize(24);
    menu2_->setHaveBox(true);
    menu2_->arrange(0, 50, 150, 0);
    text_box_ = std::make_shared<TextBox>();
    text_box_->setTextPosition(-20, 100);
    layoutEventUI();
    event_node_ = std::make_shared<DrawNode>();
}

Event::~Event()
{
}

void Event::layoutEventUI()
{
    constexpr int menu_width = 150;
    constexpr int menu_height = 100;
    int ui_width = Engine::getInstance()->getUIWidth();
    int ui_height = Engine::getInstance()->getUIHeight();
    menu2_->setPosition(ui_width / 2 - menu_width / 2, ui_height / 2 - menu_height / 2);
    talk_box_up_->setPosition(0, 0);
    talk_box_down_->setPosition(0, std::max(0, ui_height - 320));
}

void Event::showTextNotice(const std::string& text)
{
    constexpr int font_size = 20;
    layoutEventUI();
    int ui_width = Engine::getInstance()->getUIWidth();
    int ui_height = Engine::getInstance()->getUIHeight();
    int text_width = font_size * Font::getTextDrawSize(text) / 2;
    text_box_->setTexture("", -1);
    text_box_->setPosition(ui_width / 2 - text_width / 2, ui_height / 2 - font_size / 2);
    text_box_->setTextPosition(0, 0);
    text_box_->setText(text);
    text_box_->run();
}

bool Event::loadEventData()
{
    //读取talk
    /*auto talk = GrpIdxFile::getIdxContent(GameUtil::PATH() + "resource/talk.idx", GameUtil::PATH() + "resource/talk.grp", &offset, &length);
    for (int i = 0; i < offset.back(); i++)
    {
        if (talk[i])
        {
            talk[i] = talk[i] ^ 0xff;
        }
    }
    for (int i = 0; i < length.size(); i++)
    {
        std::string str = strfunc::replaceAllSubString(PotConv::cp950toutf8(talk.data() + offset[i]), "*", "");
        talk_contents_.push_back(str);
    }*/

    auto talk_all = filefunc::readFileToString(GameUtil::PATH() + "resource/talkutf8.txt");
    int index = 0;
    for (auto& line : strfunc::splitString(talk_all, "\n"))
    {
        strfunc::replaceAllSubStringRef(line, "\r", "");
        talk_contents_.push_back(line);
        talk_to_num_[line] = index;
        index++;
    }

    //读取事件，全部转为整型
    auto kdef = GrpIdxFile::getIdxContent(GameUtil::PATH() + "resource/kdef.idx", GameUtil::PATH() + "resource/kdef.grp", &offset, &length);
    kdef_.resize(length.size());
    for (int i = 0; i < length.size(); i++)
    {
        kdef_[i].resize(length[i] / sizeof(int16_t), -1);
        for (int k = 0; k < length[i] / sizeof(int16_t); k++)
        {
            kdef_[i][k] = *(int16_t*)(kdef.data() + offset[i] + k * 2);
        }
    }

    //读取离队列表
    std::string leave_txt = filefunc::readFileToString(GameUtil::PATH() + "list/leave.txt");
    strfunc::findNumbers(leave_txt, &leave_event_id_);
    if (leave_event_id_.size() > 0)
    {
        leave_event_0_ = leave_event_id_[0];
        leave_event_id_.erase(leave_event_id_.begin());
    }
    return false;
}

//返回值为是否成功执行事件
bool Event::callEvent(int event_id, RunNode* subscene, int supmap_id, int item_id, int event_index, int x, int y)
{
    bool ret = true;
    // 回家队友专用号段（2026-11-24）：5000+编号=对话，6000+编号=对其使用物品。
    //2026-11-24 起按数字段分；2026-12-11 改为按触发方式分流、上限扩到 8000（homeEventKind）——
    //编号≥1000 的队友（七美、宠物）对话号≥6000，原先在家讲话会被当成用物品
    int home_role = -1;
    int home_kind = homeEventKind(event_id, item_id, home_role);
    if (home_kind != HomeEventNone)
    {
        subscene_ = dynamic_cast<SubScene*>(subscene);
        // 与下方原版路径同构：newTalk 只 setContent + run(false)（不入栈），对话框须由这里压入绘制栈
        talk_box_->setExit(false);
        talk_box_->setVisible(true);
        RunNode::addIntoDrawTop(talk_box_);
        if (home_kind == HomeEventItem)
        {
            item_id_ = item_id;    // 与脚本 isUsingItem 同源的当前物品
            teammateItem(home_role);
        }
        else
        {
            teammateChat(home_role);
        }
        RunNode::removeFromDraw(talk_box_);
        clearTalkBox();
        return true;
    }
    if (use_script_ == 0
        && (event_id <= 0 || event_id >= kdef_.size()))
    {
        return false;
    }
    subscene_ = dynamic_cast<SubScene*>(subscene);
    submap_id_ = -1;
    if (subscene_)
    {
        subscene_->cancelWalking();
        submap_id_ = subscene_->getMapInfo()->ID;
    }

    item_id_ = item_id;
    event_index_ = event_index;
    x_ = x;
    y_ = y;

    talk_box_->setExit(false);
    talk_box_->setVisible(true);
    RunNode::addIntoDrawTop(event_node_);
    RunNode::addIntoDrawTop(talk_box_);
    int p = 0;
    exit_ = false;
    int i = 0;

    //这些宏仅为了在事件程序中简化代码，不要用在其他地方
#define REGISTER_INSTRUCT(code, function) \
    { \
    case (code): \
        LOG("{} ", #function); \
        runner(&Event::function, this, e, i); \
        break; \
    }

    if (use_script_)
    {
        auto cifa_script = std::format("{}script/event-cifa/{}.cifa", GameUtil::PATH(), event_id);
        auto cifa_c_script = std::format("{}script/event-cifa/{}.c", GameUtil::PATH(), event_id);
        if (filefunc::fileExist(cifa_script))
        {
            LOG("Event {} ({} of current scene): {}\n", event_id, event_index_, cifa_script);
            ret = ScriptCifa::getInstance()->runScript(cifa_script) == 0;
        }
        else if (filefunc::fileExist(cifa_c_script))
        {
            LOG("Event {} ({} of current scene): {}\n", event_id, event_index_, cifa_c_script);
            ret = ScriptCifa::getInstance()->runScript(cifa_c_script) == 0;
        }
        else
        {
            LOG("Event {} ({} of current scene): Cifa script not found\n", event_id, event_index_);
            ret = false;
        }
    }
    else
    {
        auto e = kdef_[event_id];
        LOG("Event {}: {}\n ", event_id, e);
        e.resize(e.size() + 20, -1);    //后面的是缓冲区，避免出错
        while (i < e.size() && !exit_)
        {
            LOG("instruct {}\n", e[i]);
            switch (e[i])
            {
                REGISTER_INSTRUCT(-1, forceExit);
                REGISTER_INSTRUCT(1, oldTalk);
                REGISTER_INSTRUCT(2, addItem);
                REGISTER_INSTRUCT(3, modifyEvent);
                REGISTER_INSTRUCT(4, isUsingItem);
                REGISTER_INSTRUCT(5, askBattle);
            case 6:
                LOG("{}: {}, {}, {}, {}\n", "tryBattle", e[i + 1], e[i + 2], e[i + 3], e[i + 4]);
                if (tryBattle(e[i + 1], e[i + 4]))
                {
                    i += e[i + 2];
                }
                else
                {
                    i += e[i + 3];
                }
                i += 5;
                break;
                REGISTER_INSTRUCT(7, forceExit);
                REGISTER_INSTRUCT(8, changeMainMapMusic);
                REGISTER_INSTRUCT(9, askJoin);

                REGISTER_INSTRUCT(10, join);
                REGISTER_INSTRUCT(11, askRest);
                REGISTER_INSTRUCT(12, rest);
                REGISTER_INSTRUCT(13, lightScene);
                REGISTER_INSTRUCT(14, darkScene);
                REGISTER_INSTRUCT(15, dead);
                REGISTER_INSTRUCT(16, inTeam);
                REGISTER_INSTRUCT(17, setSubMapLayerData);
                REGISTER_INSTRUCT(18, haveItemBool);
                REGISTER_INSTRUCT(19, oldSetScenePosition);

                REGISTER_INSTRUCT(20, teamIsFull);
                REGISTER_INSTRUCT(21, leaveTeam);
                REGISTER_INSTRUCT(22, zeroAllMP);
                REGISTER_INSTRUCT(23, setRoleUsePoison);
                REGISTER_INSTRUCT(24, dead);
                REGISTER_INSTRUCT(25, subMapViewFromTo);
                REGISTER_INSTRUCT(26, add3EventNum);
                REGISTER_INSTRUCT(27, playAnimation);
                REGISTER_INSTRUCT(28, checkRoleMorality);
                REGISTER_INSTRUCT(29, checkRoleAttack);

                REGISTER_INSTRUCT(30, walkFromTo);
                REGISTER_INSTRUCT(31, checkEnoughMoney);
                REGISTER_INSTRUCT(32, addItemWithoutHint);
                REGISTER_INSTRUCT(33, oldLearnMagic);
                REGISTER_INSTRUCT(34, addIQ);
                REGISTER_INSTRUCT(35, setRoleMagic);
                REGISTER_INSTRUCT(36, checkRoleSexual);
                REGISTER_INSTRUCT(37, addMorality);
                REGISTER_INSTRUCT(38, changeSubMapPic);
                REGISTER_INSTRUCT(39, openSubMap);

                REGISTER_INSTRUCT(40, setTowards);
                REGISTER_INSTRUCT(41, roleAddItem);
                REGISTER_INSTRUCT(42, checkFemaleInTeam);
                REGISTER_INSTRUCT(43, haveItemBool);
                REGISTER_INSTRUCT(44, play2Amination);
                REGISTER_INSTRUCT(45, addSpeed);
                REGISTER_INSTRUCT(46, addMaxMP);
                REGISTER_INSTRUCT(47, addAttack);
                REGISTER_INSTRUCT(48, addMaxHP);
                REGISTER_INSTRUCT(49, setMPType);

                REGISTER_INSTRUCT(51, askSoftStar);
                REGISTER_INSTRUCT(52, showMorality);
                REGISTER_INSTRUCT(53, showFame);
                REGISTER_INSTRUCT(54, openAllSubMap);
                REGISTER_INSTRUCT(55, checkEventID);
                REGISTER_INSTRUCT(56, addFame);
                REGISTER_INSTRUCT(57, breakStoneGate);
                REGISTER_INSTRUCT(58, fightForTop);
                REGISTER_INSTRUCT(59, allLeave);

                REGISTER_INSTRUCT(60, checkSubMapPic);
                REGISTER_INSTRUCT(61, check14BooksPlaced);
                REGISTER_INSTRUCT(62, backHome);
                REGISTER_INSTRUCT(63, setSexual);
                REGISTER_INSTRUCT(64, shop);
                REGISTER_INSTRUCT(66, playMusic);
                REGISTER_INSTRUCT(67, playWave);

            case 50:
                if (e[i + 1] > 128)
                {
                    LOG("{}\n", "checkHave5Item");
                    if (checkHave5Item(e[i + 1], e[i + 2], e[i + 3], e[i + 4], e[i + 5]))
                    {
                        i += e[i + 6];
                    }
                    else
                    {
                        i += e[i + 7];
                    }
                    i += 8;
                }
                else
                {
                    instruct_50e(e[i + 1], e[i + 2], e[i + 3], e[i + 4], e[i + 5], e[i + 6], e[i + 7], &e[i + 8]);
                    i += 8;
                }
                break;

            default:
                //不存在的指令，移动一格
                i += 1;
            }
        }
    }
    RunNode::removeFromDraw(talk_box_);
    clearTalkBox();

    RunNode::removeFromDraw(event_node_);
    event_node_->clear();

    if (subscene_)
    {
        subscene_->forceManPic(-1);
    }
    exit_ = false;
    return ret;
    //if (loop)
    //{ return 0; }
    //else
    //{ return 1; }
}

SubMapInfo* Event::getSubMapRecordFromID(int submap_id)
{
    auto submap_record = Save::getInstance()->getSubMapInfo(submap_id);
    //大地图上下文没有小地图：返回空，由调用方判空
    if (submap_record == nullptr) { submap_record = subscene_ ? subscene_->getMapInfo() : nullptr; }
    return submap_record;
}

int Event::getLeaveEvent(Role* role)
{
    for (int i = 0; i < leave_event_id_.size(); i++)
    {
        if (leave_event_id_[i] == role->ID)
        {
            return leave_event_0_ + 2 * i;
        }
    }
    return -1;
}

void Event::callLeaveEvent(Role* role)
{
    callEvent(getLeaveEvent(role));
}

void Event::forceExit()
{
    exit_ = true;
    talk_box_up_->setExit(true);
    talk_box_down_->setExit(true);
}

void Event::setUseScript(int u)
{
    use_script_ = u;
    //if (u)
    //{
    //    auto str = strfunc::readStringFromFile(GameUtil::PATH()+"script/talk.txt");
    //    strfunc::replaceAllSubStringRef(str, "\r", "");
    //    strfunc::replaceAllSubStringRef(str, "*", "");
    //    talk_contents_ = strfunc::splitString(str, "\n");
    //}
}

//原对话指令
void Event::oldTalk(int talk_id, int head_id, int style)
{
    if (talk_id < 0 || talk_id >= talk_contents_.size())
    {
        return;
    }
    auto talk_content = talk_contents_[talk_id];
    newTalk(talk_content, head_id, style, -1);
}

void Event::newTalk(const std::string& talk_content, int head_id, int style, int voice)
{
    layoutEventUI();
    auto talk = talk_box_up_;
    if (style % 2 != 0)
    {
        talk = talk_box_down_;
    }

    talk->setContent(talk_content);
    if (use_script_ == 0)
    {
        LOG("head {} style {}: {}\n", head_id, style, talk_content);
    }
    //头号 0 的对话惯例=主角台词；映射到主角 HeadID，否则女主对话仍显示男头像图 0
    talk->setHeadID(head_id == 0 ? Save::getInstance()->getRole(0)->HeadID : head_id);
    if (style == 2 || style == 3)
    {
        talk->setHeadID(-1);
    }
    if (style == 0 || style == 5)
    {
        talk->setHeadStyle(0);
    }
    if (style == 4 || style == 1)
    {
        talk->setHeadStyle(1);
    }
    if (voice >= 0)
    {
        Audio::getInstance()->playVoice(voice);
    }
    else
    {
        if (talk_to_num_.contains(talk_content))
        {
            voice = talk_to_num_[talk_content];
            Audio::getInstance()->playVoice(voice);
        }
    }
    talk->run(false);
}

//获得物品，有提示（仅底层，无提示框）
void Event::addItem(int item_id, int count)
{
    addItemWithNotice(item_id, count, "");
}

//获得物品，含提示（带可选的提示文字）
void Event::addItemWithNotice(int item_id, int count, const std::string& notice)
{
    if (Save::getInstance()->getItem(item_id) == nullptr)
    {
        LOG("addItemWithNotice: unknown item {}\n", item_id);
        return;    // 与 addItemWithoutHint 同款空守卫，未知物品不崩溃
    }
    addItemWithoutHint(item_id, count);
    layoutEventUI();
    constexpr int font_size = 20;
    constexpr int text_gap = 28;
    auto text = std::format("獲得{}  {}", Save::getInstance()->getItem(item_id)->Name, count);
    auto item_texture = TextureManager::getInstance()->getTexture("item", item_id);
    if (item_texture)
    {
        item_texture->load();
    }
    int texture_width = item_texture ? item_texture->w : 0;
    int texture_height = item_texture ? item_texture->h : 0;
    int text_width = font_size * Font::getTextDrawSize(text) / 2;
    int content_height = texture_height + text_gap + font_size;
    int ui_width = Engine::getInstance()->getUIWidth();
    int ui_height = Engine::getInstance()->getUIHeight();
    text_box_->setPosition(ui_width / 2 - texture_width / 2, ui_height / 2 - content_height / 2);
    text_box_->setTextPosition(texture_width / 2 - text_width / 2, texture_height + text_gap);
    text_box_->setText(text);
    text_box_->setTexture("item", item_id);
    std::shared_ptr<TextBox> notice_box;
    if (!notice.empty())
    {
        notice_box = std::make_shared<TextBox>();
        notice_box->setText(notice);
        notice_box->setPosition(ui_width / 2 - Font::getTextDrawSize(notice) * font_size / 4,
            ui_height / 2 - content_height / 2 - font_size - text_gap);
        text_box_->addChild(notice_box);
    }
    text_box_->run();
    if (notice_box)
    {
        text_box_->removeChild(notice_box);
    }
    text_box_->setTexture("item", -1);
}

//修改事件定义
void Event::modifyEvent(int submap_id, int event_index, int cannotWalk, int index, int event1, int event2, int event3, int currentPic, int endPic, int beginPic, int picDelay, int x, int y)
{
    if (submap_id < 0) { submap_id = submap_id_; }
    if (submap_id < 0) { return; }
    if (event_index < 0) { event_index = event_index_; }
    auto e = Save::getInstance()->getSubMapInfo(submap_id)->Event(event_index);
    //下面的值为-2表示不要修改
    if (cannotWalk >= -1) { e->CannotWalk = cannotWalk; }
    if (index >= -1) { e->Index = index; }
    if (event1 >= -1) { e->Event1 = event1; }
    if (event2 >= -1) { e->Event2 = event2; }
    if (event3 >= -1) { e->Event3 = event3; }
    if (currentPic >= -1) { e->CurrentPic = currentPic; }
    if (endPic >= -1) { e->EndPic = endPic; }
    if (beginPic >= -1) { e->BeginPic = beginPic; }
    if (picDelay >= -1) { e->PicDelay = picDelay; }
    if (x < -1) { x = e->X(); }
    if (y < -1) { y = e->Y(); }
    e->setPosition(x, y, Save::getInstance()->getSubMapInfo(submap_id));
}

//是否使用了某物品
bool Event::isUsingItem(int item_id)
{
    return item_id_ == item_id;
}

//询问战斗
bool Event::askBattle()
{
    layoutEventUI();
    menu2_->setText("是否與之過招？");
    return menu2_->run() == 0;
}

bool Event::tryBattle(int battle_id, int get_exp, int level_delta)
{
    int result = 0;
    // 测试钩子：KYS_AUTOTEST_BATTLE_LOSE=<阵号[,阵号…]> 指定阵直接判负（与 battle_debug_win 对称，回归败北分支用）
    if (const char* lose = std::getenv("KYS_AUTOTEST_BATTLE_LOSE"))
    {
        for (auto& id : strfunc::splitString(lose, ","))
        {
            if (atoi(id.c_str()) == battle_id) { clearTalkBox(); LOG("[autotest] battle {} forced lose\n", battle_id); return false; }
        }
    }
    if (GameUtil::getInstance()->getInt("game", "battle_debug_win", 0) != 0)
    {
        clearTalkBox();
        return true;
    }
    //浮动等级：战斗前按主角等级临时缩放敌方（复用阵含原版角色，战后必须还原，不落存档）
    struct EnemyStatBackup
    {
        int Level, MaxHP, MaxMP, Attack, Defence;
    };
    std::map<Role*, EnemyStatBackup> enemy_backup;
    if (level_delta != 0)
    {
        auto info = BattleMap::getInstance()->getBattleInfo(battle_id);
        int target_level = std::clamp(Save::getInstance()->getRole(0)->Level + level_delta, 1, Role::getMaxValue()->Level);
        if (info)
        {
            for (int i = 0; i < BATTLE_ENEMY_COUNT; i++)
            {
                auto r = info->Enemy[i] > 0 ? Save::getInstance()->getRole(info->Enemy[i]) : nullptr;
                if (r == nullptr || r->Level <= 0 || enemy_backup.count(r) > 0)
                {
                    continue;
                }
                enemy_backup[r] = { r->Level, r->MaxHP, r->MaxMP, r->Attack, r->Defence };
                double p = (double)target_level / r->Level;
                r->Level = target_level;
                for (auto v : { &r->MaxHP, &r->MaxMP, &r->Attack, &r->Defence, &r->HP, &r->MP })
                {
                    *v = int(*v * p + 0.5);
                }
                r->limit();
                LOG("tryBattle scale enemy {} to level {}\n", r->Name, target_level);
            }
        }
    }
    int battle_mode = GameUtil::getInstance()->getInt("game", "battle_mode");
    bool expedition33 = GameUtil::getInstance()->getInt("game", "expedition33", 0) != 0;
    LOG("Battle mode: {}\n", battle_mode);
    if (battle_mode == 0 || battle_mode == 1)
    {
        auto battle = std::make_shared<BattleScene>();
        battle->setSemiReal(battle_mode == 1);
        battle->setExpedition33(expedition33);
        battle->setID(battle_id);
        battle->setHaveFailExp(get_exp);
        result = battle->run();
    }
    else if (battle_mode == 2)
    {
        auto battle = std::make_shared<BattleSceneHades>();
        battle->setID(battle_id);
        //battle->setHaveFailExp(get_exp);
        result = battle->run();
    }
    else if (battle_mode == 3)
    {
        auto battle = std::make_shared<BattleSceneSekiro>();
        battle->setID(battle_id);
        //battle->setHaveFailExp(get_exp);
        result = battle->run();
    }
    else if (battle_mode == 4)
    {
        auto battle = std::make_shared<BattleSceneRTS>();
        battle->setID(battle_id);
        result = battle->run();
    }
    //还原静态属性；血量保留战斗残余（与原版连续战斗语义一致），夹回原上限
    for (auto& [r, b] : enemy_backup)
    {
        r->Level = b.Level;
        r->MaxHP = b.MaxHP;
        r->MaxMP = b.MaxMP;
        r->Attack = b.Attack;
        r->Defence = b.Defence;
        r->limit();
        LOG("tryBattle restore enemy {} to level {}\n", r->Name, r->Level);
    }
    clearTalkBox();
    return result == 0;
}

void Event::changeMainMapMusic(int music_id)
{
    if (subscene_)
    {
        subscene_->changeExitMusic(music_id);
    }
}

bool Event::askJoin()
{
    layoutEventUI();
    menu2_->setText("是否要求加入？");
    return menu2_->run() == 0;
}

bool Event::equipItemWithConfirm(Role* r, Item* i)
{
    if (!r || !i) { return false; }
    if (Role::isCastrateBook(i))
    {
        if (!askSelect("欲练神功，挥刀自宫！少侠考虑清楚了吗？")) { return false; }
        setSexual(r->ID, 2);
        LOG("[sexual] role {} practiced item {} and became neuter\n", r->ID, i->ID);
    }
    r->equip(i);
    return true;
}

//角色加入，同时获得对方身上的物品
void Event::join(int role_id)
{
    for (auto& r : Save::getInstance()->Team)
    {
        if (r < 0)
        {
            r = role_id;
            auto role = Save::getInstance()->getRole(r);
            for (int i = 0; i < ROLE_TAKING_ITEM_COUNT; i++)
            {
                if (role->TakingItem[i] >= 0)
                {
                    if (role->TakingItemCount[i] == 0) { role->TakingItemCount[i] = 1; }
                    addItem(role->TakingItem[i], role->TakingItemCount[i]);
                    role->TakingItem[i] = -1;
                    role->TakingItemCount[i] = 0;
                }
            }
            return;
        }
    }
}

bool Event::askRest()
{
    layoutEventUI();
    menu2_->setText("請選擇是或否？");
    return menu2_->run() == 0;
}

void Event::rest()
{
    for (auto r : Save::getInstance()->Team)
    {
        auto role = Save::getInstance()->getRole(r);
        if (role)
        {
            role->PhysicalPower = Role::getMaxValue()->PhysicalPower;
            role->HP = role->MaxHP;
            role->MP = role->MaxMP;
            role->Hurt = 0;
            role->Poison = 0;
        }
    }
}

void Event::lightScene()
{
    clearTalkBox();
    if (subscene_)
    {
        subscene_->lightScene();
    }
}

void Event::darkScene()
{
    if (subscene_)
    {
        subscene_->darkScene();
    }
}

void Event::dead()
{
    menu2_->setText("勝敗乃兵家常事");
    RunNode::exitAll(1);
    forceExit();
}

//某人是否在队伍
bool Event::inTeam(int role_id)
{
    for (auto r : Save::getInstance()->Team)
    {
        if (r == role_id)
        {
            return true;
        }
    }
    return false;
}

void Event::setSubMapLayerData(int submap_id, int layer, int x, int y, int v)
{
    auto s = getSubMapRecordFromID(submap_id);
    if (!s) { LOG("[event] setSubMapLayerData ignored: no subscene\n"); return; }
    s->LayerData(layer, x, y) = v;
}

bool Event::haveItemBool(int item_id)
{
    return Save::getInstance()->getItemCountInBag(item_id) > 0;
}

void Event::oldSetScenePosition(int x, int y)
{
    if (subscene_)
    {
        subscene_->setManViewPosition(x, y);
    }
}

bool Event::teamIsFull()
{
    for (auto r : Save::getInstance()->Team)
    {
        if (r < 0) { return false; }
    }
    return true;
}

void Event::leaveTeam(int role_id)
{
    auto save = Save::getInstance();
    for (int i = 0; i < TEAMMATE_COUNT; i++)
    {
        if (save->Team[i] == role_id)
        {
            for (int j = i; j < TEAMMATE_COUNT - 1; j++)
            {
                save->Team[j] = save->Team[j + 1];
            }
            save->Team[TEAMMATE_COUNT - 1] = -1;
            if (auto r = save->getRole(role_id); r && r->isPet())
            {
                r->releaseEquip();    //宠物离队（放生 / 剧情里的 LeaveTeam）先卸装备，免得物品一直挂在它身上
            }
            break;
        }
    }
}

void Event::zeroAllMP()
{
    auto save = Save::getInstance();
    for (auto r : save->Team)
    {
        if (r >= 0)
        {
            save->getRole(r)->MP = 0;
        }
    }
}

void Event::setRoleUsePoison(int role_id, int v)
{
    Save::getInstance()->getRole(role_id)->UsePoison = v;
}

void Event::subMapViewFromTo(int x0, int y0, int x1, int y1)
{
    if (subscene_ == nullptr) { return; }
    int incx = GameUtil::sign(x1 - x0);
    int incy = GameUtil::sign(y1 - y0);
    if (incx)
    {
        for (int i = x0; i != x1; i += incx)
        {
            subscene_->setViewPosition(i, y0);
            subscene_->drawAndPresent();
        }
    }
    if (incy)
    {
        for (int i = y0; i != y1; i += incy)
        {
            subscene_->setViewPosition(x1, i);
            subscene_->drawAndPresent();
        }
    }
    subscene_->setViewPosition(x1, y1);
}

void Event::add3EventNum(int submap_id, int event_index, int v1, int v2, int v3)
{
    auto s = getSubMapRecordFromID(submap_id);
    auto e = s->Event(event_index);
    if (e)
    {
        e->Event1 += v1;
        e->Event2 += v2;
        e->Event3 += v3;
    }
}

void Event::playAnimation(int event_index, int begin_pic, int end_pic)
{
    if (subscene_ == nullptr) { return; }
    if (event_index == -1)
    {
        int inc = GameUtil::sign(end_pic - begin_pic);
        LOG("[story] playAnimation man {} -> {}\n", begin_pic / 2, Scene::playerStoryPic(begin_pic / 2));
        for (int i = begin_pic / 2; i != end_pic / 2; i += inc)
        {
            subscene_->forceManPic(Scene::playerStoryPic(i));    //主角专属动画帧：女主 +2000
            subscene_->drawAndPresent();
        }
        subscene_->forceManPic(Scene::playerStoryPic(end_pic / 2));
        subscene_->drawAndPresent();
        //subscene_->forceManPic(-1);
    }
    else
    {
        auto e = subscene_->getMapInfo()->Event(event_index);
        if (e)
        {
            int inc = GameUtil::sign(end_pic - begin_pic);
            for (int i = begin_pic; i != end_pic; i += inc)
            {
                e->setPic(i);
                subscene_->drawAndPresent();
            }
            e->setPic(end_pic);
        }
    }
}

bool Event::checkRoleMorality(int role_id, int low, int high)
{
    auto role = Save::getInstance()->getRole(role_id);
    return (role->Morality >= low && role->Morality <= high);
}

bool Event::checkRoleAttack(int role_id, int low, int high)
{
    return (Save::getInstance()->getRole(role_id)->Attack >= low);
}

void Event::walkFromTo(int x0, int y0, int x1, int y1)
{
    if (subscene_ == nullptr) { return; }
    if (!subscene_->walkingDuration())
    {
        int incx = GameUtil::sign(x1 - x0), incy = GameUtil::sign(y1 - y0);
        for (int x = x0; x != x1; x += incx)
        {
            subscene_->tryWalk(x, y0);
            subscene_->setTowards(subscene_->calTowards(x0, y0, x, y0));
            subscene_->drawAndPresent();
        }
        for (int y = y0; y != y1; y += incy)
        {
            subscene_->tryWalk(x1, y);
            subscene_->setTowards(subscene_->calTowards(x1, y0, x1, y));
            subscene_->drawAndPresent();
        }
        subscene_->setManViewPosition(x1, y1);
        return;
    }
    subscene_->setManViewPosition(x0, y0);
    int incx = GameUtil::sign(x1 - x0), incy = GameUtil::sign(y1 - y0);
    for (int x = x0; x != x1;)
    {
        int next = x + incx;
        subscene_->setTowards(subscene_->calTowards(x, y0, next, y0));
        subscene_->walkScriptStep(next, y0);
        x = next;
    }
    for (int y = y0; y != y1;)
    {
        int next = y + incy;
        subscene_->setTowards(subscene_->calTowards(x1, y, x1, next));
        subscene_->walkScriptStep(x1, next);
        y = next;
    }
    subscene_->setManViewPosition(x1, y1);
}

bool Event::checkEnoughMoney(int money_count)
{
    return (Save::getInstance()->getMoneyCountInBag() >= money_count);
}

void Event::addItemWithoutHint(int item_id, int count)
{
    if (item_id < 0 || count == 0) { return; }
    //未知物品不入包：旧档物品表无新增信物（如200），入包后界面取Item*会空指针
    auto item = Save::getInstance()->getItem(item_id);
    if (item == nullptr)
    {
        LOG("addItemWithoutHint: unknown item id {}, ignored\n", item_id);
        return;
    }
    int pos = -1;
    auto save = Save::getInstance();
    for (int i = 0; i < ITEM_IN_BAG_COUNT; i++)
    {
        if (save->Items[i].ItemID == item_id)
        {
            pos = i;
            break;
        }
    }
    if (pos >= 0)
    {
        save->Items[pos].Count += count;
    }
    else
    {
        for (int i = 0; i < ITEM_IN_BAG_COUNT; i++)
        {
            if (save->Items[i].ItemID < 0)
            {
                pos = i;
                break;
            }
        }
        if (pos >= 0)
        {
            save->Items[pos].ItemID = item_id;
            save->Items[pos].Count = count;
        }
    }
    //当物品数量为负，需要整理背包
    if (count < 0)
    {
        arrangeBag();
    }
}

void Event::oldLearnMagic(int role_id, int magic_id, int no_display)
{
    auto r = Save::getInstance()->getRole(role_id);
    auto m = Save::getInstance()->getMagic(magic_id);
    r->learnMagic(m);
    if (no_display) { return; }
    showTextNotice(std::format("{}習得武學{}", r->Name, m->Name));
}

void Event::addIQ(int role_id, int value)
{
    auto r = Save::getInstance()->getRole(role_id);
    auto v0 = r->IQ;
    r->IQ = GameUtil::clamp(v0 + value, 0, Role::getMaxValue()->IQ);
    showTextNotice(std::format("{}資質增加{}", r->Name, r->IQ - v0));
}

void Event::setRoleMagic(int role_id, int magic_index_role, int magic_id, int level)
{
    auto r = Save::getInstance()->getRole(role_id);
    r->MagicID[magic_index_role] = magic_id;
    r->MagicLevel[magic_index_role] = level;
}

bool Event::checkRoleSexual(int sexual)
{
    if (sexual <= 255)
    {
        return Save::getInstance()->getRole(0)->Sexual == sexual;
    }
    else
    {
        return x50[0x7000] == 0;
    }
}

void Event::addMorality(int value)
{
    auto role = Save::getInstance()->getRole(0);
    role->Morality = GameUtil::clamp(role->Morality + value, 0, Role::getMaxValue()->Morality);
}

void Event::changeSubMapPic(int submap_id, int layer, int old_pic, int new_pic)
{
    auto s = getSubMapRecordFromID(submap_id);
    if (s)
    {
        for (int i1 = 0; i1 < SUBMAP_COORD_COUNT; i1++)
        {
            for (int i2 = 0; i2 < SUBMAP_COORD_COUNT; i2++)
            {
                if (s->LayerData(layer, i1, i2) == old_pic)
                {
                    s->LayerData(layer, i1, i2) = new_pic;
                }
            }
        }
    }
}

void Event::openSubMap(int submap_id)
{
    Save::getInstance()->getSubMapInfo(submap_id)->EntranceCondition = 0;
}

void Event::setTowards(int towards)
{
    if (!subscene_) { LOG("[event] setTowards ignored: no subscene\n"); return; }
    subscene_->towards_ = (Towards)towards;
    subscene_->force_man_pic_ = -1;
}

void Event::roleAddItem(int role_id, int item_id, int count)
{
    if (item_id < 0 || count == 0) { return; }
    auto role = Save::getInstance()->getRole(role_id);
    int pos = -1;
    if (role == nullptr) { return; }

    for (int i = 0; i < ROLE_MAGIC_COUNT; i++)
    {
        if (role->TakingItem[i] == item_id)
        {
            pos = i;
            break;
        }
    }
    if (pos >= 0)
    {
        role->TakingItemCount[pos] += count;
    }
    else
    {
        for (int i = 0; i < ROLE_MAGIC_COUNT; i++)
        {
            if (role->TakingItem[i] < 0)
            {
                pos = i;
                break;
            }
        }
        if (pos >= 0)
        {
            role->TakingItem[pos] = item_id;
            role->TakingItemCount[pos] = count;
        }
    }

    //整理角色的物品，注意：实际上并没有必要每次都整理
    std::map<int, int> item_count;
    for (int i = 0; i < ROLE_TAKING_ITEM_COUNT; i++)
    {
        if (role->TakingItem[i] >= 0 && role->TakingItemCount[i] > 0)
        {
            item_count[role->TakingItem[i]] += role->TakingItemCount[i];
        }
        role->TakingItem[i] = -1;
        role->TakingItemCount[i] = 0;
    }
    int k = 0;
    for (auto i : item_count)
    {
        role->TakingItem[k] = i.first;
        role->TakingItemCount[k] = i.second;
        k++;
    }
}

bool Event::checkFemaleInTeam()
{
    for (auto r : Save::getInstance()->Team)
    {
        if (r >= 0)
        {
            if (Save::getInstance()->getRole(r)->Sexual == 1) { return true; }
        }
    }
    return false;
}

void Event::play2Amination(int event_index1, int begin_pic1, int end_pic1, int event_index2, int begin_pic2, int end_pic2)
{
    if (!subscene_) { LOG("[event] play2Amination ignored: no subscene\n"); return; }
    auto e1 = subscene_->getMapInfo()->Event(event_index1);
    auto e2 = subscene_->getMapInfo()->Event(event_index2);
    if (e1 && e2)
    {
        int inc1 = GameUtil::sign(end_pic1 - begin_pic1);
        for (int i = 0; i != end_pic1 - begin_pic1; i += inc1)
        {
            e1->setPic(begin_pic1 + i);
            e2->setPic(begin_pic2 + i);
            subscene_->drawAndPresent();
        }
        e1->setPic(end_pic1);
        e2->setPic(begin_pic2 + end_pic1 - begin_pic1);
    }
}

void Event::play3Amination(int event_index1, int begin_pic1, int end_pic1, int event_index2, int begin_pic2, int event_index3, int begin_pic3)
{
    if (!subscene_) { LOG("[event] play3Amination ignored: no subscene\n"); return; }
    auto e1 = subscene_->getMapInfo()->Event(event_index1);
    auto e2 = subscene_->getMapInfo()->Event(event_index2);
    auto e3 = subscene_->getMapInfo()->Event(event_index2);
    if (e1 && e2 && e3)
    {
        int inc1 = GameUtil::sign(end_pic1 - begin_pic1);
        for (int i = 0; i != end_pic1 - begin_pic1; i += inc1)
        {
            e1->setPic(begin_pic1 + i);
            e2->setPic(begin_pic2 + i);
            e3->setPic(begin_pic3 + i);
            subscene_->drawAndPresent();
        }
        e1->setPic(end_pic1);
        e2->setPic(begin_pic2 + end_pic1 - begin_pic1);
        e3->setPic(begin_pic3 + end_pic1 - begin_pic1);
    }
}

void Event::addSpeed(int role_id, int value)
{
    auto r = Save::getInstance()->getRole(role_id);
    auto v0 = r->Speed;
    r->Speed = GameUtil::clamp(v0 + value, 0, Role::getMaxValue()->Speed);
    showTextNotice(std::format("{}輕功增加{}", r->Name, r->Speed - v0));
}

void Event::addMaxMP(int role_id, int value)
{
    auto r = Save::getInstance()->getRole(role_id);
    auto v0 = r->MaxMP;
    r->MaxMP = GameUtil::clamp(v0 + value, 0, Role::getMaxValue()->MP);
    r->MP = GameUtil::clamp(r->MP + value, 0, r->MaxMP);
    showTextNotice(std::format("{}內力增加{}", r->Name, r->MaxMP - v0));
}

void Event::addAttack(int role_id, int value)
{
    auto r = Save::getInstance()->getRole(role_id);
    auto v0 = r->Attack;
    r->Attack = GameUtil::clamp(v0 + value, 0, Role::getMaxValue()->Attack);
    showTextNotice(std::format("{}武力增加{}", r->Name, r->Attack - v0));
}

void Event::addMaxHP(int role_id, int value)
{
    auto r = Save::getInstance()->getRole(role_id);
    auto v0 = r->MaxHP;
    r->MaxHP = GameUtil::clamp(v0 + value, 0, Role::getMaxValue()->HP);
    r->HP = GameUtil::clamp(r->HP + value, 0, r->MaxHP);
    showTextNotice(std::format("{}生命增加{}", r->Name, r->MaxHP - v0));
}

void Event::setMPType(int role_id, int value)
{
    Save::getInstance()->getRole(role_id)->MPType = value;
}

bool Event::checkHave5Item(int item_id1, int item_id2, int item_id3, int item_id4, int item_id5)
{
    return (haveItemBool(item_id1) && haveItemBool(item_id2) && haveItemBool(item_id3)
        && haveItemBool(item_id4) && haveItemBool(item_id5));
}

void Event::askSoftStar()
{
    oldTalk(2547 + rand_.rand_int(18), 114, 0);
}

void Event::showMorality()
{
    showTextNotice(std::format("你的道德指數為{}", Save::getInstance()->getRole(0)->Morality));
}

void Event::showFame()
{
    showTextNotice(std::format("你的聲望指數為{}", Save::getInstance()->getRole(0)->Fame));
}

void Event::openAllSubMap()
{
    int i = 0;
    auto save = Save::getInstance();
    while (save->getSubMapInfo(i))
    {
        save->getSubMapInfo(i)->EntranceCondition = 0;
        i++;
    }
    save->getSubMapInfo(2)->EntranceCondition = 2;
    save->getSubMapInfo(38)->EntranceCondition = 2;
    save->getSubMapInfo(75)->EntranceCondition = 1;
    save->getSubMapInfo(80)->EntranceCondition = 1;
}

bool Event::checkEventID(int event_index, int value)
{
    if (!subscene_) { LOG("[event] checkEventID ignored: no subscene\n"); return false; }
    return subscene_->getMapInfo()->Event(event_index)->Event1 == value;
}

void Event::addFame(int value)
{
    auto save = Save::getInstance();
    save->getRole(0)->Fame += value;
    if (save->getRole(0)->Fame > 200 && save->getRole(0)->Fame - value <= 200)
    {
        modifyEvent(70, 11, 0, 11, 932, -1, -1, 7968, 7968, 7968, 0, 18, 21);
    }
}

void Event::breakStoneGate()
{
    playAnimation(-1, 3832 * 2, 3844 * 2);
    play3Amination(2, 3845 * 2, 3873 * 2, 3, 3874 * 2, 4, 3903 * 2);
}

//武林大会
void Event::fightForTop()
{
    std::vector<int> heads{ 8, 21, 23, 31, 32, 43, 7, 11, 14, 20, 33, 34, 10, 12, 19, 22, 56, 68, 13, 55, 62, 67, 70, 71, 26, 57, 60, 64, 3, 69 };

    for (int i = 0; i < 15; i++)
    {
        int p = rand_.rand_int(2);
        oldTalk(2854 + i * 2 + p, heads[i * 2 + p], rand_.rand_int(2) * 4 + rand_.rand_int(2));
        if (!tryBattle(102 + i * 2 + p, 0))
        {
            dead();
            return;
        }
        darkScene();
        lightScene();
        if (i % 3 == 2)
        {
            oldTalk(2891, 70, 4);
            rest();
            darkScene();
            lightScene();
        }
    }

    oldTalk(2884, 0, 3);
    oldTalk(2885, 0, 3);
    oldTalk(2886, 0, 3);
    oldTalk(2887, 0, 3);
    oldTalk(2888, 0, 3);
    oldTalk(2889, 0, 1);
    addItem(0x8F, 1);
}

//所有人离队
void Event::allLeave()
{
    auto save = Save::getInstance();
    for (int i = 1; i < TEAMMATE_COUNT; i++)
    {
        if (auto r = save->getRole(save->Team[i]); r && r->isPet())
        {
            r->releaseEquip();
        }
        save->Team[i] = -1;
    }
}

namespace
{
    //收服野怪规则表（2026-12-11）：明雷阵号 → (宠物编号, 蛤蟆功等级索引要求 = 显示等级 − 1)。不在表里的阵号不触发
    constexpr int FROG_MAGIC_ID = 22;    //蛤蟆功
    struct PetRecruitRule { int battle_id, pet_id, frog_level_index; };
    constexpr PetRecruitRule PET_RECRUIT_RULES[] = {
        { 61, 1215, 0 }, { 62, 1215, 0 }, { 63, 1215, 0 }, { 64, 1215, 0 }, { 65, 1215, 0 },    //蜘蛛：蛤蟆功 1 级起
        { 89, 1216, 3 },                                                                   //鱷魚：4 级起
        { 5, 1217, 6 }, { 6, 1217, 6 },                                                    //雪怪：7 级起
        { 66, 1218, 9 },                                                                   //巨蟒：10 级
    };
}

int Event::homeEventKind(int event_id, int item_id, int& role_id)
{
    role_id = -1;
    if (event_id < HOME_EVENT_BEGIN || event_id >= HOME_EVENT_END) { return HomeEventNone; }
    if (item_id >= 0)
    {
        role_id = event_id - 6000;
        return HomeEventItem;
    }
    role_id = event_id - 5000;
    return HomeEventChat;
}

int Event::petRecruitCandidate(int battle_id)
{
    auto save = Save::getInstance();
    for (const auto& rule : PET_RECRUIT_RULES)
    {
        if (rule.battle_id != battle_id) { continue; }
        auto pet = save->getRole(rule.pet_id);
        if (!pet)
        {
            LOG("[pet] battle #{} has no pet role {} in this save, skip\n", battle_id, rule.pet_id);    //iOS 等缺宠物行的存档
            return -1;
        }
        int frog = save->getRole(0)->getMagicLevelIndex(FROG_MAGIC_ID);    //未学为 -1
        if (frog < rule.frog_level_index)
        {
            LOG("[pet] battle #{} needs frog magic level index {}, has {}\n", battle_id, rule.frog_level_index, frog);
            return -1;
        }
        if (teamIsFull())
        {
            LOG("[pet] battle #{} team is full, skip\n", battle_id);
            return -1;
        }
        for (auto id : save->Team)
        {
            auto r = save->getRole(id);
            if (r && r->isPet())
            {
                LOG("[pet] battle #{} already has pet {} ({}), skip\n", battle_id, r->ID, r->Name);
                return -1;
            }
        }
        return rule.pet_id;
    }
    return -1;
}

bool Event::tryRecruitPet(int battle_id)
{
    int pet_id = petRecruitCandidate(battle_id);
    if (pet_id < 0) { return false; }
    //50% 概率；KYS_AUTOTEST_PET_ALWAYS 供无头回归跳过掷骰
    if (!std::getenv("KYS_AUTOTEST_PET_ALWAYS") && rand_.rand_int(2) != 0)
    {
        LOG("[pet] battle #{} roll failed\n", battle_id);
        return false;
    }
    auto pet = Save::getInstance()->getRole(pet_id);
    LOG("[pet] battle #{} offers pet {} ({})\n", battle_id, pet->ID, pet->Name);
    //大地图上下文：对话框由这里压入 / 移出绘制栈（做法同回家队友那段）
    talk_box_->setExit(false);
    talk_box_->setVisible(true);
    RunNode::addIntoDrawTop(talk_box_);
    bool take = askSelect(std::format("{}伏低身子，似有歸順之意．可要收牠入隊？", pet->Name));
    if (take)
    {
        pet->resetAsNewPet();
        join(pet->ID);
        newTalk(std::format("{}加入了隊伍．", pet->Name), pet->HeadID, 0, -1);
        LOG("[pet] recruited pet {} ({})\n", pet->ID, pet->Name);
    }
    else
    {
        LOG("[pet] player declined pet {}\n", pet->ID);
    }
    RunNode::removeFromDraw(talk_box_);
    clearTalkBox();
    return take;
}

bool Event::checkSubMapPic(int submap_id, int event_index, int pic)
{
    auto s = getSubMapRecordFromID(submap_id);
    if (s)
    {
        auto e = s->Event(event_index);
        {
            if (e)
            {
                return (e->CurrentPic == pic || e->BeginPic == pic || e->EndPic == pic);
            }
        }
    }
    return false;
}

bool Event::check14BooksPlaced()
{
    if (!subscene_) { LOG("[event] check14BooksPlaced ignored: no subscene\n"); return false; }
    for (int i = 11; i <= 24; i++)
    {
        if (subscene_->getMapInfo()->Event(i)->CurrentPic != 4664)
        {
            return false;
        }
    }
    return true;
}

void Event::backHome(int event_index1, int begin_pic1, int end_pic1, int event_index2, int begin_pic2, int end_pic2)
{
    if (!subscene_) { LOG("[event] backHome ignored: no subscene\n"); return; }
    subscene_->forceManPic(-2);
    play2Amination(event_index1, begin_pic1, end_pic1, event_index2, begin_pic2, end_pic2);
    RunNode::exitAll(1);
    forceExit();
}

//帶路：把主角直接送进目标子场景的指定位置（2026-12-13，河洛客栈接引使）。与读档 / 控制台传送同一条路径——
//MainScene::dealEvent 开头消费 force_submap_；大地图坐标由脚本先用 setMainMapPosition 设到该图外景入口，以后走出该图就站在山门外
void Event::goToSubMap(int submap_id, int x, int y)
{
    if (!subscene_ || !Save::getInstance()->getSubMapInfo(submap_id) || x < 0 || y < 0)
    {
        LOG("[event] goToSubMap ignored: subscene={}, submap {} ({}, {})\n", subscene_ != nullptr, submap_id, x, y);
        return;
    }
    MainScene::getInstance()->forceEnterSubScene(submap_id, x, y);
    //只关当前子场景及其之上的节点：按下标 1 关，在测试入口（读档后强制进图，标题界面还在栈底）会把大地图也关掉、游戏直接退出
    int index = subscene_->shared_from_this() ? RunNode::rootIndexOf(subscene_->shared_from_this()) : -1;
    RunNode::exitAll(index > 0 ? index : 1);
    forceExit();
}

void Event::setSexual(int role_id, int value)
{
    Save::getInstance()->getRole(role_id)->Sexual = value;
}

void Event::shop()
{
    oldTalk(0xB9E, 0x6F, 0);
    auto shop = std::make_shared<UIShop>();
    shop->setShopID(rand_.rand_int(5));
    int result = shop->run();
    if (result < 0)
    {
    }
    else
    {
        oldTalk(0xBA0, 0x6F, 0);
    }
}

void Event::playMusic(int music_id)
{
    Audio::getInstance()->playMusic(music_id);
}

void Event::playWave(int wave_id)
{
    Audio::getInstance()->playASound(wave_id);
}

void Event::arrangeBag()
{
    std::map<int, int> item_count;
    auto save = Save::getInstance();
    for (int i = 0; i < ITEM_IN_BAG_COUNT; i++)
    {
        if (save->Items[i].ItemID >= 0 && save->Items[i].Count > 0)
        {
            item_count[save->Items[i].ItemID] += save->Items[i].Count;
        }
        save->Items[i].ItemID = -1;
        save->Items[i].Count = 0;
    }
    int k = 0;
    for (auto i : item_count)
    {
        save->Items[k].ItemID = i.first;
        save->Items[k].Count = i.second;
        k++;
    }
}

void Event::clearTalkBox()
{
    talk_box_up_->setContent("");
    talk_box_down_->setContent("");
}

void Event::setTeamMember(int index, int role_id)
{
    if (index >= 0 && index < TEAMMATE_COUNT)
    {
        Save::getInstance()->Team[index] = role_id;
    }
}

int Event::getTeamMember(int index) const
{
    return index >= 0 && index < TEAMMATE_COUNT ? Save::getInstance()->getTeamMateID(index) : -1;
}

void Event::setSubMapEventData(int submap_id, int event_index, int offset, int value)
{
    auto* s = getSubMapRecordFromID(submap_id);
    auto* event = s ? s->Event(event_index) : nullptr;
    if (event)
    {
        *(MAP_INT*)(event + offset) = value;
    }
}

int Event::getSubMapEventData(int submap_id, int event_index, int offset)
{
    auto* s = getSubMapRecordFromID(submap_id);
    auto* event = s ? s->Event(event_index) : nullptr;
    return event ? *(MAP_INT*)(event + offset) : 0;
}

int Event::getSubMapLayerData(int submap_id, int layer, int x, int y)
{
    auto* s = getSubMapRecordFromID(submap_id);
    return s ? s->LayerData(layer, x, y) : 0;
}

int Event::getEventKey()
{
    text_box_->setText("");
    text_box_->setTexture("", 0);
    const int key = text_box_->run();
    event_node_->clear();
    switch (key)
    {
    case SDLK_LEFT: return 154;
    case SDLK_RIGHT: return 156;
    case SDLK_UP: return 158;
    case SDLK_DOWN: return 152;
    default: return key;
    }
}

void Event::drawEventImage(int type, int image_id, int x, int y)
{
    if (type == 0)
    {
        event_node_->Infos.emplace_back(DrawNode::Info{ 1, x, y, submap_id_ < 0 ? "mmap" : "smap", image_id });
    }
    else if (type == 1)
    {
        event_node_->Infos.emplace_back(DrawNode::Info{ 1, x, y, "head", image_id });
    }
}

void Event::delayEvent(int milliseconds)
{
    Engine::getInstance()->delay(milliseconds);
}

void Event::setMainMapPosition(int x, int y)
{
    MainScene::getInstance()->setManPosition(x, y);
}

//50扩展指令
//虽然有一定程度的支持，但是这不表示推荐使用
void Event::instruct_50e(int code, int e1, int e2, int e3, int e4, int e5, int e6, int* code_ptr, int* code_value)
{
    int index = 0, len = 0, offset = 0;
    char *char_ptr = nullptr, *char_ptr1 = nullptr;
    int* save_int_ptr = nullptr;
    int i1 = 0;
    int i2 = 0;
    std::string str;
    std::vector<std::string> strs;

    auto save = Save::getInstance();

    switch (code)
    {
    case 0:    //赋值
        x50[e1] = e2;
        break;
    case 1:    //数组赋值，e2不为0表示仅要一个字节
        index = e3 + e_GetValue(0, e1, e4);
        x50[index] = e_GetValue(1, e1, e5);
        if (e2) { x50[index] = x50[index] & 0x000000ff; }
        break;
    case 2:    //数组取值
        index = e3 + e_GetValue(0, e1, e4);
        x50[e5] = x50[index];
        if (e2) { x50[index] = x50[index] & 0x000000ff; }
        break;
    case 3:    //基本运算
        index = e_GetValue(0, e1, e5);
        switch (e2)
        {
        case 0:
            x50[e3] = x50[e4] + index;
            break;
        case 1:
            x50[e3] = x50[e4] - index;
            break;
        case 2:
            x50[e3] = x50[e4] * index;
            break;
        case 3:
            if (index != 0) { x50[e3] = x50[e4] / index; }
            break;
        case 4:
            if (index != 0) { x50[e3] = x50[e4] % index; }
            break;
        case 5:
            if (index != 0) { x50[e3] = uint32_t(x50[e4]) / index; }
            break;
        }
        break;
    case 4:    //判断变量，改写跳转标记
        x50[0x7000] = 0;
        index = e_GetValue(0, e1, e4);
        switch (e2)
        {
        case 0:
            if (!(x50[e3] < index)) { x50[0x7000] = 1; }
            break;
        case 1:
            if (!(x50[e3] <= index)) { x50[0x7000] = 1; }
            break;
        case 2:
            if (!(x50[e3] == index)) { x50[0x7000] = 1; }
            break;
        case 3:
            if (!(x50[e3] != index)) { x50[0x7000] = 1; }
            break;
        case 4:
            if (!(x50[e3] >= index)) { x50[0x7000] = 1; }
            break;
        case 5:
            if (!(x50[e3] > index)) { x50[0x7000] = 1; }
            break;
        case 6:
            x50[0x7000] = 0;
            break;
        case 7:
            x50[0x7000] = 1;
            break;
        }
        break;
    case 5:    //全部清零
        memset(x50, 0, sizeof(x50));
        break;
    case 6: break;
    case 7: break;
    case 8:    //读对话
        index = e_GetValue(0, e1, e2);
        char_ptr = (char*)&x50[e3];
        sprintf(char_ptr, "%s", talk_contents_[index].c_str());
        break;
    case 9:    //格式化字串
        e4 = e_GetValue(0, e1, e4);
        char_ptr = (char*)&x50[e2];
        char_ptr1 = (char*)&x50[e3];
        sprintf(char_ptr, char_ptr1, e4);
        break;
    case 10:    //字串长度
        x50[e2] = Font::getTextDrawSize((char*)&x50[e1]);
        break;
    case 11:    //合并字串
        char_ptr = (char*)&x50[e1];
        char_ptr1 = (char*)&x50[e2];
        sprintf(char_ptr, "%s%s", char_ptr, char_ptr1);
        break;
    case 12:    //制造一个是空格的字串
        //Note: here the width of one 'space' is the same as one Chinese character.
        e3 = e_GetValue(0, e1, e3);
        char_ptr = (char*)&x50[e2];
        for (int i = 0; i < e3 / 2; i++)
        {
            *char_ptr = char(0x20);
            char_ptr++;
        }
        *char_ptr = char(0);
        break;
    case 13: break;
    case 14: break;
    case 15: break;
    case 16:    //写存档数据
        e3 = e_GetValue(0, e1, e3);
        e4 = e_GetValue(1, e1, e4);
        e5 = e_GetValue(2, e1, e5);
        e4 *= 2;
        save_int_ptr = nullptr;
        switch (e2)
        {
        case 0: save_int_ptr = (int*)((char*)(save->getRole(e3)) + e4); break;
        case 1: save_int_ptr = (int*)((char*)(save->getItem(e3)) + e4); break;
        case 2: save_int_ptr = (int*)((char*)(save->getSubMapInfo(e3)) + e4); break;
        case 3: save_int_ptr = (int*)((char*)(save->getMagic(e3)) + e4); break;
        case 4: save_int_ptr = (int*)((char*)(save->getShop(e3)) + e4); break;
        }
        if (save_int_ptr) { *save_int_ptr = e5; }
        break;
    case 17:    //读存档数据
        e3 = e_GetValue(0, e1, e3);
        e4 = e_GetValue(1, e1, e4);
        e4 *= 2;
        switch (e2)
        {
        case 0: x50[e5] = *(int*)((char*)(save->getRole(e3)) + e4); break;
        case 1: x50[e5] = *(int*)((char*)(save->getItem(e3)) + e4); break;
        case 2: x50[e5] = *(int*)((char*)(save->getSubMapInfo(e3)) + e4); break;
        case 3: x50[e5] = *(int*)((char*)(save->getMagic(e3)) + e4); break;
        case 4: x50[e5] = *(int*)((char*)(save->getShop(e3)) + e4); break;
        }
        break;
    case 18:    //写队伍数据
        e2 = e_GetValue(0, e1, e2);
        e3 = e_GetValue(1, e1, e3);
        save->Team[e2] = e3;
        break;
    case 19:    //读队伍数据
        e2 = e_GetValue(0, e1, e2);
        x50[e3] = save->Team[e2];
        break;
    case 20:    //获取物品个数
        e2 = e_GetValue(0, e1, e2);
        x50[e3] = save->getItemCountInBag(e2);
        break;
    case 21:    //写场景事件数据
        e2 = e_GetValue(0, e1, e2);
        e3 = e_GetValue(1, e1, e3);
        e4 = e_GetValue(2, e1, e4);
        e5 = e_GetValue(3, e1, e5);
        *(MAP_INT*)(save->getSubMapInfo(e2)->Event(e3) + e4) = e5;
        break;
    case 22:    //读场景事件数据
        e2 = e_GetValue(0, e1, e2);
        e3 = e_GetValue(1, e1, e3);
        e4 = e_GetValue(2, e1, e4);
        x50[e5] = *(MAP_INT*)(save->getSubMapInfo(e2)->Event(e3) + e4);
        break;
    case 23:
        e2 = e_GetValue(0, e1, e2);
        e3 = e_GetValue(1, e1, e3);
        e4 = e_GetValue(2, e1, e4);
        e5 = e_GetValue(3, e1, e5);
        e6 = e_GetValue(4, e1, e6);
        save->getSubMapInfo(e2)->LayerData(e3, e4, e5) = e6;
        break;
    case 24:
        e2 = e_GetValue(0, e1, e2);
        e3 = e_GetValue(1, e1, e3);
        e4 = e_GetValue(2, e1, e4);
        e5 = e_GetValue(3, e1, e5);
        x50[e6] = save->getSubMapInfo(e2)->LayerData(e3, e4, e5);
        break;
    case 25:    //强行写入内存地址，不要了，自己看着办
        e5 = e_GetValue(0, e1, e5);
        e6 = e_GetValue(1, e1, e6);
        break;
    case 26:    //读内存地址，同上
        e6 = e_GetValue(0, e1, e6);
        break;
    case 27:    //读名字到变量
        e3 = e_GetValue(0, e1, e3);
        char_ptr = (char*)&x50[e4];
        switch (e2)
        {
        case 0: sprintf(char_ptr, "%s", save->getRole(e3)->Name.c_str()); break;
        case 1: sprintf(char_ptr, "%s", save->getItem(e3)->Name.c_str()); break;
        case 2: sprintf(char_ptr, "%s", save->getSubMapInfo(e3)->Name.c_str()); break;
        case 3: sprintf(char_ptr, "%s", save->getMagic(e3)->Name.c_str()); break;
        }
        break;
    case 28:    //28~31为战斗指令，不要了
        break;
    case 29: break;
    case 30: break;
    case 31: break;
    case 32:    //修改下一条指令
        e3 = e_GetValue(0, e1, e3);
        if (use_script_ == 0)
        {
            *(code_ptr + e3) = x50[e2];
        }
        else
        {
            *code_ptr = e3;
            *code_value = x50[e2];
        }
        break;
    case 33:    //画一个字串
        e3 = e_GetValue(0, e1, e3);
        e4 = e_GetValue(1, e1, e4);
        e5 = e_GetValue(2, e1, e5);
        char_ptr = (char*)&x50[e2];
        event_node_->Infos.emplace_back(DrawNode::Info{ 0, e3, e4, char_ptr });
        break;
    case 34:    //画一个背景框，废弃
        e2 = e_GetValue(0, e1, e2);
        e3 = e_GetValue(1, e1, e3);
        e4 = e_GetValue(2, e1, e4);
        e5 = e_GetValue(3, e1, e5);
        Engine::getInstance()->fillColor({ 0, 0, 0, 128 }, e2, e3, e4, e5);
        break;
    case 35:    //暂停等待按键
        text_box_->setText("");
        text_box_->setTexture("", 0);
        x50[e1] = text_box_->run();
        event_node_->clear();
        switch (x50[e1])
        {
        case SDLK_LEFT: x50[e1] = 154; break;
        case SDLK_RIGHT: x50[e1] = 156; break;
        case SDLK_UP: x50[e1] = 158; break;
        case SDLK_DOWN: x50[e1] = 152; break;
        }
        break;
    case 36:    //画带背景框的字串等待按键，如果按下的是y设置跳转指示为0
        e3 = e_GetValue(0, e1, e3);
        e4 = e_GetValue(1, e1, e4);
        e5 = e_GetValue(2, e1, e5);
        char_ptr = (char*)&x50[e2];
        talk_box_up_->setContent(char_ptr);
        talk_box_up_->setHeadID(-1);
        talk_box_up_->setHeadStyle(2);
        x50[0x7000] = talk_box_up_->run();
        break;
    case 37:    //延时
        Engine::getInstance()->delay(e2 = e_GetValue(0, e1, e2));
        break;
    case 38:    //随机数
        e2 = e_GetValue(0, e1, e2);
        x50[e3] = rand_.rand_int(e2);
        break;
    case 39:
    case 40:    //菜单
    {
        e2 = e_GetValue(0, e1, e2);
        e5 = e_GetValue(1, e1, e5);
        e6 = e_GetValue(2, e1, e6);
        for (int i = 0; i < e2; i++)
        {
            char_ptr = (char*)&x50[x50[e3 + i]];
            strs.push_back(std::to_string(i) + char_ptr);
        }
        auto menu = std::make_shared<MenuText>();
        menu->setStrings(strs);
        menu->setPosition(e5, e6);
        x50[e4] = menu->run() + 1;
    }
    break;
    case 41:    //画一张图
        e3 = e_GetValue(0, e1, e3);
        e4 = e_GetValue(1, e1, e4);
        e5 = e_GetValue(2, e1, e5);
        switch (e2)
        {
        case 0:
            if (submap_id_ < 0)
            {
                event_node_->Infos.emplace_back(DrawNode::Info{ 1, e3, e4, "mmap", e5 });
            }
            else
            {
                event_node_->Infos.emplace_back(DrawNode::Info{ 1, e3, e4, "smap", e5 });
            }
            break;
        case 1: event_node_->Infos.emplace_back(DrawNode::Info{ 1, e3, e4, "head", e5 }); break;
        }
        break;
    case 42:    //改变主地图坐标
        e2 = e_GetValue(0, e1, e2);
        e3 = e_GetValue(0, e1, e3);
        MainScene::getInstance()->setManPosition(e2, e3);
        break;
    case 43:    //调用另外事件
        e2 = e_GetValue(0, e1, e2);
        e3 = e_GetValue(1, e1, e3);
        e4 = e_GetValue(2, e1, e4);
        e5 = e_GetValue(3, e1, e5);
        e6 = e_GetValue(4, e1, e6);
        x50[0x7100] = e3;
        x50[0x7101] = e4;
        x50[0x7102] = e5;
        x50[0x7103] = e6;
        callEvent(e2);
        break;
    case 44:    //44~47为战斗指令，不要了
        break;
    case 45: break;
    case 46:
        e2 = e_GetValue(0, e1, e2);
        e3 = e_GetValue(1, e1, e3);
        e4 = e_GetValue(2, e1, e4);
        e5 = e_GetValue(3, e1, e5);
        e6 = e_GetValue(4, e1, e6);
        for (int i1 = e2; i1 < e2 + e4 - 1; i1++)
        {
            for (int i2 = e3; i1 < e3 + e5 - 1; i2++)
            {
                //bfield[4, i1, i2] : = e6;
            }
        }
        break;
    case 47: break;
    case 48:    //自己调试吧，懒得管
        for (int i = e1; i < e1 + e2 - 1; i++)
        {
            LOG("x50[%d]=%d\n", i, x50[i]);
        }
        break;
    case 49: break;
    case 50:    //输入名字，删除
        e2 = e_GetValue(0, e1, e2);
        e3 = e_GetValue(1, e1, e3);
        e4 = e_GetValue(2, e1, e4);
        e5 = e_GetValue(3, e1, e5);
        switch (e2)
        {
        case 0: char_ptr1 = &save->getRole(e3)->Name[0]; break;
        case 1: char_ptr1 = &save->getItem(e3)->Name[0]; break;
        case 2: char_ptr1 = &save->getMagic(e3)->Name[0]; break;
        case 3: char_ptr1 = &save->getSubMapInfo(e3)->Name[0]; break;
        }
        str = "請輸入名字：";
        char_ptr1 = (char*)&str[1];
        break;
    case 51: break;
    case 52:    //判断某人是否已掌握某武学等级
        e2 = e_GetValue(0, e1, e2);
        e3 = e_GetValue(1, e1, e3);
        e4 = e_GetValue(2, e1, e4);
        x50[0x7000] = 1;
        if (save->getRole(e2)->getMagicLevelIndex(e3) + 1 >= e4) { x50[0x7000] = 0; }
        break;
    case 53: break;
    case 54: break;
    case 55: break;
    case 56: break;
    case 57: break;
    case 58: break;
    case 59: break;
    case 60: break;
    default: break;
    }
}

// ===== ccjh 扩展 API =====
static Role* playerRole() { return Save::getInstance()->getRole(0); }

int Event::getSect() { auto r = playerRole(); return r ? r->SectID : -1; }

void Event::setSect(int sect_id, int generation)
{
    auto r = playerRole();
    if (!r) { return; }
    r->SectID = sect_id;
    r->SectGeneration = (sect_id == -2) ? 0 : generation;
    r->SectContribution = 0;    // 拜师/叛门均重置贡献
}

int Event::getContribution() { auto r = playerRole(); return r ? r->SectContribution : 0; }

void Event::addContribution(int v)
{
    auto r = playerRole();
    if (r) { r->SectContribution = GameUtil::clamp(r->SectContribution + v, 0, 100000); }
}

int Event::getFavor(int role_id)
{
    auto r = Save::getInstance()->getRole(role_id);
    return r ? r->Favor : -1;
}

void Event::addFavor(int role_id, int v)
{
    auto r = Save::getInstance()->getRole(role_id);
    if (r && r->Favor >= 0)     // -1 表示非好感对象，不可培养
    {
        r->Favor = GameUtil::clamp(r->Favor + v, 0, 100);
    }
}

int Event::getMarried() { auto r = playerRole(); return r ? r->MarriageID : -1; }

void Event::marry(int role_id)
{
    auto p = playerRole();
    auto n = Save::getInstance()->getRole(role_id);
    // 裁决1：仅拒当前已婚（>=0）；离异(-2)可再婚，再婚后黯然销魂掌资格（==-2）自然失效
    if (!p || !n || role_id <= 0 || p->MarriageID >= 0 || n->MarriageID >= 0) { return; }
    p->MarriageID = role_id;
    n->MarriageID = 0;          // 配偶指向玩家（玩家编号恒为 0）
    // 婚姻加成（规格第3节）：双方 MaxHP+50、攻防+5；divorce 时收回
    p->MaxHP += 50; p->HP += 50; p->Attack += 5; p->Defence += 5;
    n->MaxHP += 50; n->HP += 50; n->Attack += 5; n->Defence += 5;
}

void Event::divorce()
{
    auto p = playerRole();
    if (!p || p->MarriageID < 0) { return; }
    auto n = Save::getInstance()->getRole(p->MarriageID);
    // 收回婚姻加成（HP 不低于 1）
    p->MaxHP = (std::max)(1, p->MaxHP - 50); p->HP = (std::min)(p->HP, p->MaxHP); p->Attack -= 5; p->Defence -= 5;
    if (n) { n->MaxHP = (std::max)(1, n->MaxHP - 50); n->HP = (std::min)(n->HP, n->MaxHP); n->Attack -= 5; n->Defence -= 5; }
    if (n) { n->MarriageID = -2; }
    p->MarriageID = -2;         // 心碎态：学习黯然销魂掌的前提
}

// ===== M2 门派系统 API =====
bool Event::askSelect(const std::string& text)
{
    layoutEventUI();
    menu2_->setText(text);
    return menu2_->run() == 0;
}

bool Event::checkRoleIQ(int role_id, int min_value, int max_value)
{
    auto r = Save::getInstance()->getRole(role_id);
    return r && r->IQ >= min_value && r->IQ <= max_value;
}

// ---------------------------------------------------------------------------
// 回家队友系统（2026-11-24）：小蝦米居（图0）队友下队在场。
// SubScene::onEntrance 投放（运行态，不落存档），E1=5000+编号 / E2=6000+编号。
// ---------------------------------------------------------------------------
void Event::teammateChat(int role_id)
{
    auto save = Save::getInstance();
    auto r = save->getRole(role_id);
    if (!r) { return; }
    LOG("[home] teammateChat {} ({})\n", role_id, r->Name);
    clearTalkBox();
    if (r->isPythonHumanForm())
    {
        //巨蟒化形后会说话了（规则仍是宠物，只有台词按人形给；台词待主人定稿）
        newTalk(r->HP < r->MaxHP / 3 ? "「嘶……鱗下還隱隱作痛，不礙事．」" : "「洞裏潮氣重，我在這兒曬曬太陽．」", r->HeadID, 0, -1);
        return;
    }
    if (r->isPet())
    {
        //宠物不会说话：按种类给动作描述，受伤 / 平时各一句（台词主人 2026-12-11 定稿）
        static const char* PET_HOME_TALK[4][2] = {
            { "蜘蛛蜷在牆角，八隻眼睛半闔着，腿部微微顫動．", "蜘蛛沿著牆角吐絲結網，見你看牠，停了停，又低了頭．" },
            { "鱷魚趴在水缸邊，尾巴拖在地上，一動不動．", "鱷魚半個身子浸在水缸裏，只露出一雙眼睛，慢悠悠地眨了一下．" },
            { "雪怪抱著膝蓋坐在簷下，白毛上沾著血跡，見你走近，低低地哼了一聲．", "雪怪蹲在院裏捧著一隻大碗舔得乾乾淨淨，見你看牠，咧嘴露出一口白牙．" },
            { "巨蟒盤在樑柱上，信子吐得斷斷續續，鱗片間滲著血．", "巨蟒從房樑上垂下頭來，繞著你的手腕鬆鬆纏了一圈，又滑開了．" },
        };
        int i = r->ID - 1215;
        if (i < 0 || i >= 4) { return; }
        newTalk(r->HP < r->MaxHP / 3 ? PET_HOME_TALK[i][0] : PET_HOME_TALK[i][1], r->HeadID, 0, -1);
        return;
    }
    if (r->HP < r->MaxHP / 3)
    {
        newTalk(std::format("{}受了傷，臉色發白：「這點傷……不礙事．」", r->Name), r->HeadID, 0, -1);
        return;
    }
    auto married = save->getRole(0)->MarriageID;
    if (married == role_id)
    {
        newTalk("「回來啦．飯在竈上溫着，先喫飯．」", r->HeadID, 0, -1);
        return;
    }
    auto favor = r->Favor;
    if (favor >= 80)
    {
        newTalk("「你回來了．今日武莊的桂花開了，我折了一枝，插在你案頭．」", r->HeadID, 0, -1);
    }
    else if (favor >= 40)
    {
        newTalk("「回來了？路上辛苦．武林中最近不太平，早些歇息．」", r->HeadID, 0, -1);
    }
    else
    {
        newTalk(std::format("「……嗯．」（{}似乎還不太親近你）", r->Name), r->HeadID, 0, -1);
    }
}

void Event::teammateItem(int role_id)
{
    auto save = Save::getInstance();
    auto player = save->getRole(0);
    auto r = save->getRole(role_id);
    auto item = save->getItem(item_id_);
    if (!r || !item) { return; }
    clearTalkBox();
    // 鴛鴦玉佩：在家对队友使用=求婚/离婚（2026-11-24 从掌门处迁移）
    if (item_id_ == 200)
    {
        if (player->MarriageID >= 0)
        {
            if (player->MarriageID == role_id
                && askSelect("你已有了心上人．是否協議離婚？（好感清零，且將心碎．）"))
            {
                addFavor(role_id, -100);
                divorce();
                newTalk("從此相忘於江湖．", 0, 0, -1);
            }
            return;
        }
        if (r->Favor < 80)
        {
            newTalk(std::format("{}收下玉佩，又輕輕放回你手中：「這……太貴重了．」（好感不足 80）", r->Name), r->HeadID, 0, -1);
            return;
        }
        if (askSelect(std::format("是否向{}求婚？（好感{}，需持鴛鴦玉佩）", r->Name, r->Favor)))
        {
            marry(role_id);
            addItemWithoutHint(200, -1);
            newTalk("今日結為連理，此生不離．", 0, 0, -1);
        }
        return;
    }
    // 通用物品：药品直接喂 / 装备直接穿（与战斗逻辑同源）
    if (r->canUseItem(item))
    {
        r->useItem(item);
        showTextNotice(std::format("{}使用了{}", r->Name, item->Name));
    }
    else
    {
        newTalk(std::format("{}搖了搖頭：「這東西我用不上．」", r->Name), r->HeadID, 0, -1);
    }
}

bool Event::hasMagic(int role_id, int magic_id)
{
    auto r = Save::getInstance()->getRole(role_id);
    if (!r) { return false; }
    for (int i = 0; i < ROLE_MAGIC_COUNT; i++)
    {
        if (r->MagicID[i] == magic_id && r->MagicLevel[i] > 0) { return true; }
    }
    return false;
}

// 门派学武功数据驱动：武功与价格读 sect 表（tools/add_sect_table.py 维护），
// 掌门脚本经 getsectmagic/learnsectmagic 按槽位访问，调派换武功零脚本改动
// 28 槽价目（2026-12-13 由 12 扩容）：入门60 / 镇派150，武库 slot3-12 原十档不动；
// 新增 slot13-28 由贱到贵 40×2 / 60×2 / 80×4 / 120×4 / 150×4——学武功菜单按槽序列出，即按价目排
static constexpr int SectMagicPrice[SECT_MAGIC_SLOTS] = { 60, 150, 40, 80, 120, 150, 40, 80, 120, 150, 150, 150,
                                                          40, 40, 60, 60, 80, 80, 80, 80, 120, 120, 120, 120, 150, 150, 150, 150 };

int Event::getSectMagic(int slot)
{
    auto r = playerRole();
    auto save = Save::getInstance();
    if (!r || slot < 0 || slot >= SECT_MAGIC_SLOTS || r->SectID < 0 || r->SectID >= save->getSectCount())
    {
        return -1;
    }
    auto sect = save->getSect(r->SectID);
    return sect && sect->Magics[slot] > 0 ? sect->Magics[slot] : -1;    // 0 与 -1 均为空槽
}

std::string Event::getSectMagicName(int slot)
{
    auto m = Save::getInstance()->getMagic(getSectMagic(slot));
    return m ? m->Name : "";
}

int Event::getSectMagicPrice(int slot)
{
    return slot >= 0 && slot < SECT_MAGIC_SLOTS ? SectMagicPrice[slot] : 0;
}

int Event::learnSectMagic(int slot)
{
    int mid = getSectMagic(slot);
    if (mid < 0) { return -2; }
    if (hasMagic(0, mid)) { return 0; }
    auto r = playerRole();
    if (!r->canLearnMagicBySexual(mid)) { return -3; }    //门派武功仅传本门性别（无性两派皆拒），扣贡献前拦
    int price = getSectMagicPrice(slot);
    if (r->SectContribution < price) { return -1; }
    r->SectContribution -= price;
    oldLearnMagic(0, mid, 0);
    return 1;
}

int Event::getSectMagicCount()
{
    return SECT_MAGIC_SLOTS;
}
