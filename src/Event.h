#pragma once
#include "DrawNode.h"
#include "FunctionTrait.h"
#include "GameUtil.h"
#include "Menu.h"
#include "Random.h"
#include "SubScene.h"
#include "Talk.h"

//event_id表示在kdef中的编号，event_index表示在场景中的编号

class Event
{
private:
    Event();
    virtual ~Event();

public:
    static Event* getInstance()
    {
        static Event e;
        return &e;
    }

private:
    std::vector<int> offset, length;
    std::vector<std::string> talk_contents_;
    std::vector<std::vector<int>> kdef_;

    std::unordered_map<std::string, int> talk_to_num_;

    int leave_event_0_;
    std::vector<int> leave_event_id_;

    //两个对话，用于上面和下面，两个可以同时显示
    //视需要可增加更多
    std::shared_ptr<RunNode> talk_box_;
    std::shared_ptr<Talk> talk_box_up_, talk_box_down_;

    //专用于显示确认和取消选项
    std::shared_ptr<MenuText> menu2_;
    //专用于显示一个文本框
    std::shared_ptr<TextBox> text_box_;
    int event_id_ = -1;

    RandomDouble rand_;

public:
    bool loadEventData();    //加载事件数据
    //这里再设计
    bool callEvent(int event_id, RunNode* subscene = nullptr, int supmap_id = -1, int item_id = -1, int event_index = -1, int x = -1, int y = -1);    //调用指令的内容写这里

private:
    SubScene* subscene_;
    int submap_id_;
    int x_, y_;
    int event_index_;
    int item_id_;
    Item* item_;
    //Save* save_;
    bool exit_ = false;
    int use_script_ = 1;

private:
    SubMapInfo* getSubMapRecordFromID(int submap_id);
    void layoutEventUI();
    void showTextNotice(const std::string& text);

public:
    int getLeaveEvent(Role* role);
    void callLeaveEvent(Role* role);
    void forceExit();
    void setUseScript(int u);

    bool isExiting() { return exit_; }

public:
    //以下大部分参数为int，请注意游戏数据中使用的是int16_t，有降低效率的可能
    //void clear() {}
    void oldTalk(int talk_id, int head_id, int style);
    void newTalk(const std::string& talk_content, int head_id, int style, int voice);
    void addItem(int item_id, int count);
    void addItemWithNotice(int item_id, int count, const std::string& notice);
    void modifyEvent(int submap_id, int event_index, int cannotWalk, int Num, int Event1, int Event2, int Event3,
        int BeginPic1, int EndPic, int BeginPic2, int PicDelay, int x, int y);
    bool isUsingItem(int item_id);
    bool askBattle();
    bool tryBattle(int battle_id, int get_exp, int level_delta = 0);
    void changeMainMapMusic(int music_id);
    bool askJoin();
    void join(int role_id);
    //修炼/装备秘籍（2026-12-03）：自宫秘籍（葵花宝典/辟邪剑谱）先弹"挥刀自宫"确认，确认后主角变无性再装备；取消返回 false
    bool equipItemWithConfirm(Role* r, Item* i);
    bool askRest();
    void rest();
    void lightScene();
    void darkScene();
    void dead();
    bool inTeam(int role_id);
    void setSubMapLayerData(int submap_id, int layer, int x, int y, int v);
    bool haveItemBool(int item_id);
    void oldSetScenePosition(int x, int y);
    bool teamIsFull();
    void leaveTeam(int role_id);
    void zeroAllMP();
    void setRoleUsePoison(int role_id, int v);
    //void blank() {}
    void subMapViewFromTo(int x0, int y0, int x1, int y1);
    void add3EventNum(int submap_id, int event_index, int v1, int v2, int v3);
    void playAnimation(int event_index, int begin_pic, int end_pic);
    bool checkRoleMorality(int role_id, int low, int high);
    bool checkRoleAttack(int role_id, int low, int high);
    void walkFromTo(int x0, int y0, int x1, int y1);
    bool checkEnoughMoney(int money_count);
    void addItemWithoutHint(int item_id, int count);
    void oldLearnMagic(int role_id, int magic_id, int no_display);
    void addIQ(int role_id, int value);
    void setRoleMagic(int role_id, int magic_index_role, int magic_id, int level);
    bool checkRoleSexual(int sexual);
    void addMorality(int value);
    void changeSubMapPic(int submap_id, int layer, int old_pic, int new_pic);
    void openSubMap(int submap_id);
    void setTowards(int towards);
    void roleAddItem(int role_id, int item_id, int count);
    bool checkFemaleInTeam();
    void play2Amination(int event_index1, int begin_pic1, int end_pic1, int event_index2, int begin_pic2, int end_pic2);
    void play3Amination(int event_index1, int begin_pic1, int end_pic1, int event_index2, int begin_pic2, int event_index3, int begin_pic3);
    void addSpeed(int role_id, int value);
    void addMaxMP(int role_id, int value);
    void addAttack(int role_id, int value);
    void addMaxHP(int role_id, int value);
    void setMPType(int role_id, int value);
    bool checkHave5Item(int item_id1, int item_id2, int item_id3, int item_id4, int item_id5);
    void askSoftStar();
    void showMorality();
    void showFame();
    void openAllSubMap();
    bool checkEventID(int event_index, int value);
    void addFame(int value);
    // ccjh 扩展：门派/好感/婚姻 cifa API（玩家 = 角色 0）
    int getSect();                       // 玩家门派编号
    void setSect(int sect_id, int generation);   // 拜师；sect_id=-2 表示叛门（清贡献）
    int getContribution();
    void addContribution(int v);
    int getFavor(int role_id);
    void addFavor(int role_id, int v);
    int getMarried();                    // -1 未婚 / >=0 配偶编号 / -2 离异
    void marry(int role_id);
    void divorce();
    // M2：门派系统脚本 API
    bool askSelect(const std::string& text);              // 是/否选择菜单，返回 true=是
    bool checkRoleIQ(int role_id, int min_value, int max_value);   // 资质区间检查（含边界）
    bool hasMagic(int role_id, int magic_id);             // 角色已会该武功
    // 回家队友系统（2026-11-24）：小蝦米居队友在场对话/用物品/玉佩求婚
    void teammateChat(int role_id);
    void teammateItem(int role_id);
    // 收服野怪（2026-12-11）
    //tryRecruitPet：明雷战斗胜利后调用，返回是否收服入队；阵号不在表内 / 条件不满足 / 未掷中时静默返回 false
    //petRecruitCandidate：收服资格（不含概率与确认框），返回此刻可收服的宠物编号，不具备返回 -1 并打日志
    bool tryRecruitPet(int battle_id);
    int petRecruitCandidate(int battle_id);
    // 回家队友专用号段（5000–7999）的分流：带物品触发的是用物品（6000+编号），否则是对话（5000+编号）。
    //编号≥1000 的队友两个数字段重叠，不能按数字段分。返回 HomeEventNone / Chat / Item，role_id 带回对应角色编号
    enum HomeEvent { HomeEventNone = 0, HomeEventChat, HomeEventItem };
    static int homeEventKind(int event_id, int item_id, int& role_id);
    //回家队友专用号段的上下限（2026-12-11 由 7000 扩到 8000）：投放、绘制、撤桩三处统一引用，别再各写各的数字
    static constexpr int HOME_EVENT_BEGIN = 5000;
    static constexpr int HOME_EVENT_END = 8000;
    // 门派学武功数据驱动（sect 表槽位）：武功/价格不再硬编码于掌门脚本
    int getSectMagic(int slot);            // 玩家门派槽位武功（0-27），空槽/无门派 -1
    std::string getSectMagicName(int slot);
    int getSectMagicPrice(int slot);       // 槽位档位价：入门60/镇派150/武库40-150
    int getSectMagicCount();               // 槽数（28）：脚本循环用 getsectmagiccount()，别再写死 12
    int learnSectMagic(int slot);          // 1=习得 0=已会 -1=贡献不足 -2=无效槽
    void breakStoneGate();
    void fightForTop();
    void allLeave();
    bool checkSubMapPic(int submap_id, int event_index, int pic);
    bool check14BooksPlaced();
    void backHome(int event_index1, int begin_pic1, int end_pic1, int event_index2, int begin_pic2, int end_pic2);
    void goToSubMap(int submap_id, int x, int y);    // 帶路：直接送进目标子场景（cifa: gotosubmap），不在子场景里时忽略
    void setSexual(int role_id, int value);
    void shop();
    void playMusic(int music_id);
    void playWave(int wave_id);

    void arrangeBag();
    void clearTalkBox();

    void setTeamMember(int index, int role_id);
    int getTeamMember(int index) const;
    void setSubMapEventData(int submap_id, int event_index, int offset, int value);
    int getSubMapEventData(int submap_id, int event_index, int offset);
    int getSubMapLayerData(int submap_id, int layer, int x, int y);
    int getEventKey();
    void drawEventImage(int type, int image_id, int x, int y);
    void delayEvent(int milliseconds);
    void setMainMapPosition(int x, int y);

    void blank() {}

    const std::string& getTalkContent(int talk_id)
    {
        if (talk_id < 0 || talk_id >= talk_contents_.size())
        {
            static const std::string empty;
            return empty;
        }
        return talk_contents_[talk_id];
    }

private:
    int x50[0x10000];

public:
    int e_GetValue(int bit, int t, int x)
    {
        int i = t & (1 << bit);
        if (i == 0)
        {
            return x;
        }
        else
        {
            return x50[x];
        }
    }

    //扩展的50指令，传入下一个指令的指针，某一条需要
    void instruct_50e(int code, int e1, int e2, int e3, int e4, int e5, int e6, int* code_ptr = nullptr, int* code_value = nullptr);

    //某些指令需要绘图
    std::shared_ptr<DrawNode> event_node_;

public:
    void print_e(const std::vector<int>& e, int i, int size)
    {
        auto v = std::vector<int>(e.begin() + i, e.begin() + i + size);
        LOG("{}\n", v);
    }

    template <typename F, typename C, std::size_t... I>
        requires check_return_type<F, C, void>::value
    void runner_impl(F f, C* c, const std::vector<int>& e, int& i, std::index_sequence<I...>)
    {
        auto cur_i = i;
        i += sizeof...(I) + 1;
        print_e(e, cur_i + 1, sizeof...(I));
        (c->*f)(e[I + cur_i + 1]...);
    }

    template <typename F, typename C, std::size_t... I>
        requires check_return_type<F, C, bool>::value
    void runner_impl(F f, C* c, const std::vector<int>& e, int& i, std::index_sequence<I...>)
    {
        auto cur_i = i;
        i += sizeof...(I) + 1;
        print_e(e, cur_i + 1, sizeof...(I) + 2);
        if ((c->*f)(e[I + cur_i + 1]...))
        {
            i += e[i];
        }
        else
        {
            i += e[i + 1];
        }
        i += 2;
    }

    template <typename F, typename C>
    void runner(F f, C* c, const std::vector<int>& e, int& i)
    {
        runner_impl(f, c, e, i, std::make_index_sequence<arg_counter<F, C>::value>{});
    }
};
