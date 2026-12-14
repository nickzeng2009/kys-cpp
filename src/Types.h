#pragma once
#include "Point.h"
#include <cstdint>
#include <string>
#include <vector>

using MAP_INT = int16_t;

template <typename T>
struct MapSquare
{
    MapSquare() {}

    MapSquare(int size) :
        MapSquare() { resize(size); }

    ~MapSquare()
    {
        if (data_)
        {
            delete[] data_;
        }
    }

    //不会保留原始数据
    void resize(int x)
    {
        if (data_)
        {
            delete[] data_;
        }
        data_ = new T[x * x];
        line_ = x;
    }

    T& data(int x, int y) { return data_[x + line_ * y]; }

    T& data(int x) { return data_[x]; }

    int size() { return line_; }

    int squareSize() { return line_ * line_; }

    void setAll(T v)
    {
        for (int i = 0; i < squareSize(); i++)
        {
            data_[i] = v;
        }
    }

    void copyTo(MapSquare* ms)
    {
        for (int i = 0; i < squareSize(); i++)
        {
            ms->data_[i] = data_[i];
        }
    }

    void copyFrom(MapSquare* ms)
    {
        for (int i = 0; i < squareSize(); i++)
        {
            data_[i] = ms->data_[i];
        }
    }

private:
    T* data_ = nullptr;
    int line_ = 0;
};

using MapSquareInt = MapSquare<MAP_INT>;

//前置声明
struct Role;
struct Item;
struct Magic;
struct SubMapInfo;
struct Shop;
class Save;

enum
{
    SUBMAP_COORD_COUNT = 64,
    SUBMAP_LAYER_COUNT = 6,
    MAINMAP_COORD_COUNT = 480,
    SUBMAP_EVENT_COUNT = 200,    //单场景最大事件数
    ITEM_IN_BAG_COUNT = 1000,    //最大物品数
    TEAMMATE_COUNT = 6,          //最大队伍人员数
};

enum
{
    ROLE_MAGIC_COUNT = 10,
    ROLE_TAKING_ITEM_COUNT = 4,

    MAX_MAGIC_LEVEL = 999,
    MAX_MAGIC_LEVEL_INDEX = 9,

    ROLE_INTERNAL_COUNT = 4,
};

enum
{
    SHOP_ITEM_COUNT = 5,
};

enum class ActType_t : int
{
    None = -1,
    Medcine,
    Fist,
    Sword,
    Knife,
    Unusual,
};

enum class OperationType_t : int
{
    None = -1,
    Light,
    Heavy,
    Long,
    Slash,
    Item,
};

using AT = ActType_t;
using OT = OperationType_t;

//成员函数若是开头大写，并且无下划线，则可以直接访问并修改

//存档中的角色数据
struct RoleSave
{
public:
    int ID;
    int HeadID, IncLife, UnUse;
    char Name_hold[20], Nick_hold[20];    //占位
    int Sexual;                   //性别 0-男 1 女 2 其他
    int Level;
    int Exp;
    int HP, MaxHP, Hurt, Poison, PhysicalPower;
    int ExpForMakeItem;
    int Equip0, Equip1;
    //int Frame[15];    //动作帧数，改为不在此处保存，故实际无用，另外延迟帧数对效果几乎无影响，废弃
    int EquipMagic[4];     //装备武学
    int EquipMagic2[4];    //装备被动武学
    int EquipItem;         //装备物品
    int Frame[6];          //帧数，现仅用于占位
    int MPType, MP, MaxMP;
    int Attack, Speed, Defence, Medicine, UsePoison, Detoxification, AntiPoison, Fist, Sword, Knife, Unusual, HiddenWeapon;
    int Knowledge, Morality, AttackWithPoison, AttackTwice, Fame, IQ;
    int PracticeItem;
    int ExpForItem;
    int MagicID[ROLE_MAGIC_COUNT], MagicLevel[ROLE_MAGIC_COUNT];
    int TakingItem[ROLE_TAKING_ITEM_COUNT], TakingItemCount[ROLE_TAKING_ITEM_COUNT];
    int InternalID[ROLE_INTERNAL_COUNT], InternalLevel[ROLE_INTERNAL_COUNT];
    std::string Name, Nick;

    // ccjh 扩展：门派/好感/婚姻，见 docs/superpowers/specs/2026-11-15-kys-ccjh扩展-design.md
    int SectID = -1;           // -1 无门派，-2 已叛出
    int SectGeneration = 0;    // 辈分，掌门=0
    int SectContribution = 0;  // 门派贡献点
    int Favor = -1;            // -1 非好感对象，0-100 可培养
    int MarriageID = -1;       // -1 未婚，>=0 配偶编号，-2 离异（心碎态）

    //已修成的属性型秘籍位图，bit=该书在全部属性型秘籍中按编号排序的序号；每名角色仅可修成一次
    int PracticedBookMask = 0;

    //装备限制（收服野怪，2026-12-11）：位图 1 武器 / 2 防具 / 4 秘籍；-1 不限。默认必须 -1（0 = 什么都不能装备）。
    //消费方只有 Role::canUseItem；新列放 glz::meta<Role> 末尾（NewSave.h），与 ALTER TABLE ADD COLUMN 的位置一致
    int EquipLimit = -1;
};

//实际的角色数据，基类之外的通常是战斗属性
struct Role : public RoleSave
{
public:
    int Team = 0;
    int FaceTowards = 0, Dead = 0, Step = 0;
    int Pic = 0, BattleSpeed = 0;
    int ExpGot = 0, Auto = 0;
    int FightFrame[5] = { -1 };
    int FightingFrame = 0;
    int Moved = 0, Acted = 0;
    int ActTeam = 0;    //选择行动阵营 0-我方，1-非我方，画效果层时有效

    int SelectedMagic = -1;

    int Progress = 0;

    struct ShowString
    {
        struct Color_t
        {
            uint8_t r, g, b, a;
        };

        std::string Text;
        Color_t Color;
        int Size = 0;
    };

    //显示文字效果使用
    struct ActionShowInfo
    {
        std::vector<ShowString> ShowStrings;
        int BattleHurt = 0;
        int ProgressChange = 0;
        int Effect = -1;

        ActionShowInfo()
        {
            clear();
        }

        void clear()
        {
            ShowStrings.clear();
            BattleHurt = 0;
            ProgressChange = 0;
            Effect = -1;
        }
    };

    ActionShowInfo Show;

private:
    int X_ = 0, Y_ = 0;
    int prevX_ = 0, prevY_ = 0;

public:
    MapSquare<Role*>* position_layer_ = nullptr;

    void setRolePositionLayer(MapSquare<Role*>* l) { position_layer_ = l; }

    void setPosition(int x, int y);

    void setPositionOnly(int x, int y)
    {
        X_ = x;
        Y_ = y;
    }

    void setPrevPosition(int x, int y)
    {
        prevX_ = x;
        prevY_ = y;
    }

    void resetPosition() { setPosition(prevX_, prevY_); }

    int X() { return X_; }

    int Y() { return Y_; }

    //带role的，表示后面的参数是人物武功栏
    int getRoleShowLearnedMagicLevel(int i);
    int getRoleMagicLevelIndex(int i);

    int getLearnedMagicCount();
    int getMagicLevelIndex(Magic* magic);
    int getMagicLevelIndex(int magic_id);
    int getMagicOfRoleIndex(Magic* magic);
    int getEquipMagicOfRoleIndex(Magic* magic);

    std::vector<Magic*> getLearnedMagics();

    void limit();

    int learnMagic(Magic* magic);
    int learnMagic(int magic_id);

    //武功性别门禁（2026-12-03）：-1 不限；门派武功=所属门派 sect.性别限制（少林 0 男 / 峨嵋 1 女），
    //无性（2）对两派一律拒绝；散门武功按 magic 表「性别限制」列（默认 -1 不限）
    bool canLearnMagicBySexual(Magic* m);
    bool canLearnMagicBySexual(int magic_id);
    bool isImmuneToBattleStatus(int type);    //对某种异常状态是否免疫（所会武功的 magic「免疫状态」位图）
    //自宫秘籍（葵花宝典 #93 / 辟邪剑谱 #78，仅男可修；修成后变无性）——设计常量，不走存档列
    static bool isCastrateBook(Item* i);
    //秘籍性别门禁：自宫秘籍仅男；挂武功的按武功门禁
    bool canPracticeBySexual(Item* i);
    //「装备限制」位图是否允许该物品：武器、防具、秘籍三类受限，药品暗器不受限
    bool canEquipByLimit(Item* i);

    //宠物（收服野怪，2026-12-11）：编号 1215–1218 蜘蛛 / 鱷魚 / 雪怪 / 巨蟒——设计常量，全队同时只能有一只
    static bool isPetId(int role_id) { return role_id >= 1215 && role_id <= 1218; }
    bool isPet() { return isPetId(ID); }
    //巨蟒化形（2026-12-12 主人裁定：只有巨蟒、25 级起、规则仍是宠物，只换形象）。
    //形象全跟着头像编号走（战斗包 fight/fight{头像} / 头像 / 在家站姿 / 对话头像），所以化形 = 换头像编号
    static constexpr int PYTHON_ID = 1218, PYTHON_HEAD = 98, PYTHON_HUMAN_HEAD = 998, PYTHON_HUMAN_LEVEL = 25;
    bool isPythonHumanForm() const { return ID == PYTHON_ID && HeadID == PYTHON_HUMAN_HEAD; }
    //升级后调用：巨蟒到 25 级换成人形头像并让战斗帧缓存失效；返回本次是否化形
    bool tryPythonTransform();
    //新建角色 / 收服宠物的初始属性随机（原 RandomRole::randomizeRole 的随机部分，建号与收服共用）
    void randomizeInitialStats();
    //宠物入队重置：卸下装备与秘籍、专属武功回到 1 级、1 级 0 经验、状态清空，再随机属性（气血内力全满）
    void resetAsNewPet();
    //卸下武器、防具、秘籍，物品的 User 释放回可用（原版队友离队不脱装备；目前只有宠物离队 / 重新收服时用）
    void releaseEquip();

    bool isAuto() { return Auto != 0 || Team != 0; }

    void addShowString(std::string text, ShowString::Color_t color = { 255, 255, 255, 255 }, int size = 28) { Show.ShowStrings.push_back({ text, color, size }); }

    void clearShowStrings() { Show.ShowStrings.clear(); }

    //麻痹状态下的有效速度（速度减半）
    int effectiveSpeed() const { return Speed / (StatusPara ? 2 : 1); }

    int movedDistance() { return abs(X_ - prevX_) + abs(Y_ - prevY_); }

    int getActProperty(int type)
    {
        switch (type)
        {
        case 0: return Medicine; break;
        case 1: return Fist; break;
        case 2: return Sword; break;
        case 3: return Knife; break;
        case 4: return Unusual; break;
        }
        return 0;
    }

    bool canUseItem(Item* i);
    void useItem(Item* i);
    void levelUp();
    bool canLevelUp();
    int getLevelUpExp(int level);
    bool canFinishedItem();
    int getFinishedExpForItem(Item* i);
    bool hasPracticedBook(Item* i);
    void markPracticedBook(Item* i);

    void equip(Item* i);

    //以下3个函数的返回值为需要显示的数值
    int medicine(Role* r2);
    int detoxification(Role* r2);
    int usePoison(Role* r2);

public:
    int AI_Action = 0;
    int AI_MoveX = 0, AI_MoveY = 0;
    int AI_ActionX = 0, AI_ActionY = 0;
    Magic* AI_Magic = nullptr;
    Item* AI_Item = nullptr;

public:
    int Network_Action = 0;
    int Network_MoveX = 0;
    int Network_MoveY = 0;
    int Network_ActionX = 0;
    int Network_ActionY = 0;
    Magic* Network_Magic = nullptr;
    Item* Network_Item = nullptr;

public:
    int RealID = -1;
    bool Networked = false;
    bool Competing = false;

public:
    Pointf Pos;            //亚像素的直角坐标
    Pointf RealTowards;    //面对的方向，计算攻击位置，击退方向等
    //以下用于一些被动移动的计算，例如闪身，击退等，主动移动可以直接修改坐标
    Pointf Velocity;        //指该质点的速度，每帧据此计算坐标
    Pointf Acceleration;    //加速度
    int HurtFrame = 0;      //正在受到伤害
    int CoolDown = 0;       //冷却
    int Attention = 0;      //出场
    int Invincible = 0;     //无敌时间
    int Frozen = 0;         //静止时间
    int Shake = 0;          //震动时间

    int HaveAction = 0;        //开始行动
    int ActType = -1;          //医拳剑刀特
    int ActFrame = 0;          //行动帧数
    int PreActTimer = 0;       //上次行动的时间
    int OperationType = -1;    //0-点攻击，1-面攻击，2-远程，3-闪身， 4-物品，5-防御
    int OperationCount = 0;    //使用同一攻击的计数
    int HurtThisFrame = 0;     //一帧内受到伤害累积
    int FindingWay = 0;        //ai正在找路

    double Posture = 0;    //架势，用于格挡崩防等
    int Breathless = 0;    //气绝
    Magic* UsingMagic = nullptr;
    Item* UsingItem = nullptr;

    int WalkingStep = 0;    //行走步数，在不行动且有位移时会增加

    int Sheild = 0;    //被攻击或格挡会掉盾，盾为0时才会掉血

    //以下为武功附加的异常状态（战斗临时，resetBattleInfo 自动清零；ccjh 扩展）
    int StatusPara = 0;     //麻痹：速度减半
    int StatusBurn = 0;     //烧伤：攻击减半
    int StatusConfuse = 0;  //混乱：剩余回合数，行动时几率攻击自己
    int StatusFrozen = 0;   //冰冻：无法行动，每回合几率解除

public:
    static Role* getMaxValue()
    {
        static Role max_role_value;
        return &max_role_value;
    }

    static std::vector<int>& level_up_list()
    {
        static std::vector<int> list;
        return list;
    }

    static void setMaxValue();
    static void setLevelUpList();
    void resetBattleInfo();
};

//存档中的物品数据
struct ItemSave
{
    int ID;    
    char Name_hold[80];
    char Introduction_hold[60];
    int MagicID, HiddenWeaponEffectID, User, EquipType, ShowIntroduction;
    int ItemType;    //0剧情，1装备，2秘笈，3药品，4暗器
    int UnKnown5, UnKnown6, UnKnown7;
    int AddHP, AddMaxHP, AddPoison, AddPhysicalPower, ChangeMPType, AddMP, AddMaxMP;
    int AddAttack, AddSpeed, AddDefence, AddMedicine, AddUsePoison, AddDetoxification, AddAntiPoison;
    int AddFist, AddSword, AddKnife, AddUnusual, AddHiddenWeapon, AddKnowledge, AddMorality, AddAttackTwice, AddAttackWithPoison;
    int OnlySuitableRole, NeedMPType, NeedMP, NeedAttack, NeedSpeed, NeedUsePoison, NeedMedicine, NeedDetoxification;
    int NeedFist, NeedSword, NeedKnife, NeedUnusual, NeedHiddenWeapon, NeedIQ;
    int NeedExp, NeedExpForMakeItem, NeedMaterial;
    int MakeItem[5], MakeItemCount[5];
    std::string Name;
    std::string Introduction;
};

//实际的物品数据
struct Item : ItemSave
{
public:
    static int MoneyItemID;
    static int CompassItemID;

public:
    bool isCompass();
    static void setSpecialItems();
};

//存档中的武学数据（无适合对应翻译，而且武侠小说中的武学近于魔法，暂且如此）
struct MagicSave
{
    int ID;
    char Name_hold[20];
    int Unknown[5];
    int SoundID;
    int MagicType;    //1-拳，2-剑，3-刀，4-特殊
    int EffectID;
    int HurtType;          //0-普通，1-吸取MP
    int AttackAreaType;    //0-点，1-线，2-十字，3-面
    int NeedMP, WithPoison;
    int StatusType = 0;    //攻击附加状态：0-无，1-麻痹，2-中毒，3-烧伤，4-混乱，5-冰冻（ccjh 扩展）
    int StatusRate = 0;    //附加状态触发几率（百分比）
    int CureStatus = 0;    //解除状态位图：1-麻痹，2-烧伤，4-混乱，8-冰冻；>0 为辅助武功（对己方使用、不造成伤害）（ccjh 扩展）
    int Sect = -1;         //门派归属（名义，2026-11-30）：-1 散人 / 0-13 sect 编号；相克/STAB 唯一来源，读档时由模板收敛。默认必须 -1（同结构体惯例 0 会让缺列旧档全变少林）
    int NeedSexual = -1;   //性别限制（2026-12-03）：-1 不限 / 0 男 / 1 女；门派武功=所属门派 sect.性别限制，读档由模板收敛。默认 -1（0 会让缺列旧档全变男限定）
    int ImmuneStatus = 0;  //免疫状态位图（2026-12-06）：1-麻痹，2-烧伤，4-混乱，8-冰冻；角色所会武功里任一门带对应位，该状态对其施加无效
                           //（Role::isImmuneToBattleStatus，如 #222 金烏刀法=8）。中毒无位。默认 0 = 无免疫
    int Attack[10], SelectDistance[10], AttackDistance[10], AddMP[10], HurtMP[10];
    std::string Name;
};

struct Magic : MagicSave
{
    int calNeedMP(int level_index) { return NeedMP * ((level_index + 2) / 2); }

    int calMaxLevelIndexByMP(int mp, int max_level);
};

//存档中的子场景数据
//约定：Scene表示游戏中运行的某个Element实例，而Map表示存储的数据
struct SubMapInfoSave
{
    int ID;
    char Name_hold[20];
    int ExitMusic, EntranceMusic;
    int JumpSubMap, EntranceCondition;
    int MainEntranceX1, MainEntranceY1, MainEntranceX2, MainEntranceY2;
    int EntranceX, EntranceY;
    int ExitX[3], ExitY[3];
    int JumpX, JumpY, JumpReturnX, JumpReturnY;
    std::string Name;
};

//场景事件数据
struct SubMapEvent
{
    //event1为主动触发，event2为物品触发，event3为经过触发
    MAP_INT CannotWalk, Index, Event1, Event2, Event3, CurrentPic, EndPic, BeginPic, PicDelay;

private:
    MAP_INT X_, Y_;

public:
    MAP_INT X() { return X_; }

    MAP_INT Y() { return Y_; }

    void setPosition(int x, int y, SubMapInfo* submap_record);

    void setPic(int pic)
    {
        BeginPic = pic;
        CurrentPic = pic;
        EndPic = pic;
    }
};

//实际的场景数据
struct SubMapInfo : public SubMapInfoSave
{
public:
    MAP_INT& LayerData(int layer, int x, int y)
    {
        return layer_data_[layer][x + y * SUBMAP_COORD_COUNT];
    }

    MAP_INT& Earth(int x, int y)
    {
        return LayerData(0, x, y);
    }

    MAP_INT& Building(int x, int y)
    {
        return LayerData(1, x, y);
    }

    MAP_INT& Decoration(int x, int y)
    {
        return LayerData(2, x, y);
    }

    MAP_INT& EventIndex(int x, int y)
    {
        return LayerData(3, x, y);
    }

    MAP_INT& BuildingHeight(int x, int y)
    {
        return LayerData(4, x, y);
    }

    MAP_INT& DecorationHeight(int x, int y)
    {
        return LayerData(5, x, y);
    }

    SubMapEvent* Event(int x, int y)
    {
        int i = EventIndex(x, y);
        return Event(i);
    }

    SubMapEvent* Event(int i)
    {
        if (i < 0 || i >= SUBMAP_EVENT_COUNT)
        {
            return nullptr;
        }
        return &events_[i];
    }

private:
    MAP_INT layer_data_[SUBMAP_LAYER_COUNT][SUBMAP_COORD_COUNT * SUBMAP_COORD_COUNT];
    SubMapEvent events_[SUBMAP_EVENT_COUNT];
};

//存档中的商店数据
struct ShopSave
{
    int ItemID[SHOP_ITEM_COUNT], Total[SHOP_ITEM_COUNT], Price[SHOP_ITEM_COUNT];
};

//实际商店数据
struct Shop : ShopSave
{
};

// 门派定义（静态表 sect，随新开档拷贝）
constexpr int SECT_MAGIC_SLOTS = 28;    // sect 表「镇派武功N」槽数（2026-12-13 由 12 扩容）：引擎 / cifa / 工具链都以它为准
struct Sect
{
    int ID = 0;
    std::string Name;
    int SubMapID = -1;      // 据点子地图编号
    int GoodBad = 0;        // 0 正 1 邪
    int Magics[SECT_MAGIC_SLOTS] = {};    // 门派可学武功编号（28 槽：入门 / 镇派 + 武库），-1 与 0 均为空位
    int NeedIQ = 0;         // 资质下限
    int NeedMorality = 0;   // 品德下限
    int NeedSexual = -1;    // -1 不限 0 男 1 女
    int LeaderID = -1;      // 掌门角色编号
};