#include "Types.h"
#include "GameUtil.h"
#include "Random.h"
#include "Save.h"
#include "filefunc.h"
#include "strfunc.h"
#include <climits>

//设置人物坐标，若输入值为负，相当于从人物层清除
void Role::setPosition(int x, int y)
{
    if (position_layer_ == nullptr)
    {
        X_ = x;
        Y_ = y;
        return;
    }
    if (X_ >= 0 && Y_ >= 0)
    {
        position_layer_->data(X_, Y_) = nullptr;
    }
    if (x >= 0 && y >= 0)
    {
        position_layer_->data(x, y) = this;
    }
    X_ = x;
    Y_ = y;
}

//显示用的，比内部数组用的多1
int Role::getRoleShowLearnedMagicLevel(int i)
{
    return getRoleMagicLevelIndex(i) + 1;
}

//获取武学等级，返回值是0~9，可以直接用于索引武功的威力等数据
int Role::getRoleMagicLevelIndex(int i)
{
    int l = MagicLevel[i] / 100;
    if (l < 0)
    {
        l = 0;
    }
    if (l > 9)
    {
        l = 9;
    }
    return l;
}

//已学习武学的数量
int Role::getLearnedMagicCount()
{
    int n = 0;
    for (int i = 0; i < ROLE_MAGIC_COUNT; i++)
    {
        if (MagicID[i] > 0)
        {
            n++;
        }
    }
    return n;
}

//依据武学指针获取等级，-1表示未学得
int Role::getMagicLevelIndex(Magic* magic)
{
    return getMagicLevelIndex(magic->ID);
}

int Role::getMagicLevelIndex(int magic_id)
{
    for (int i = 0; i < ROLE_MAGIC_COUNT; i++)
    {
        if (MagicID[i] == magic_id)
        {
            return getRoleMagicLevelIndex(i);
        }
    }
    return -1;
}

//武学在角色的栏位编号
int Role::getMagicOfRoleIndex(Magic* magic)
{
    if (magic)
    {
        for (int i = 0; i < ROLE_MAGIC_COUNT; i++)
        {
            if (MagicID[i] == magic->ID)
            {
                return i;
            }
        }
    }
    return -1;
}

int Role::getEquipMagicOfRoleIndex(Magic* magic)
{
    if (magic)
    {
        for (int i = 0; i < 4; i++)
        {
            if (EquipMagic[i] == magic->ID)
            {
                return i;
            }
        }
    }
    return -1;
}

std::vector<Magic*> Role::getLearnedMagics()
{
    std::vector<Magic*> v;
    for (int i = 0; i < ROLE_MAGIC_COUNT; i++)
    {
        auto m = Save::getInstance()->getMagic(MagicID[i]);
        if (m)
        {
            v.push_back(m);
        }
    }
    return v;
}

//限制人物的属性
void Role::limit()
{
    auto limit2 = [&](int& v, int v1, int v2)
    {
        if (v < v1)
        {
            v = v1;
        }
        if (v > v2)
        {
            v = v2;
        }
    };

    auto r_max = Role::getMaxValue();
    limit2(Level, 0, r_max->Level);

    limit2(Exp, 0, r_max->Exp);
    limit2(ExpForItem, 0, r_max->Exp);
    limit2(ExpForMakeItem, 0, r_max->Exp);

    limit2(Poison, 0, r_max->Poison);

    limit2(MaxHP, 0, r_max->HP);
    limit2(MaxMP, 0, r_max->MP);
    limit2(HP, 0, MaxHP);
    limit2(MP, 0, MaxMP);
    limit2(PhysicalPower, 0, r_max->PhysicalPower);

    limit2(Attack, 0, r_max->Attack);
    limit2(Defence, 0, r_max->Defence);
    limit2(Speed, 0, r_max->Speed);

    limit2(Medicine, 0, r_max->Medicine);
    limit2(UsePoison, 0, r_max->UsePoison);
    limit2(Detoxification, 0, r_max->Detoxification);
    limit2(AntiPoison, 0, r_max->AntiPoison);

    limit2(Fist, 0, r_max->Fist);
    limit2(Sword, 0, r_max->Sword);
    limit2(Knife, 0, r_max->Knife);
    limit2(Unusual, 0, r_max->Unusual);
    limit2(HiddenWeapon, 0, r_max->HiddenWeapon);

    limit2(Knowledge, 0, r_max->Knowledge);
    limit2(Morality, 0, r_max->Morality);
    limit2(AttackWithPoison, 0, r_max->AttackWithPoison);
    limit2(Fame, 0, r_max->Fame);
    limit2(IQ, 0, r_max->IQ);

    for (int i = 0; i < ROLE_MAGIC_COUNT; i++)
    {
        limit2(MagicLevel[i], 0, MAX_MAGIC_LEVEL);
    }
}

int Role::learnMagic(Magic* magic)
{
    if (magic == nullptr || magic->ID <= 0)
    {
        return -1;
    }    //武学id错误
    return learnMagic(magic->ID);
}

int Role::learnMagic(int magic_id)
{
    if (magic_id <= 0)
    {
        return -1;
    }
    if (!canLearnMagicBySexual(magic_id))
    {
        return -4;    //性别不符（门派武功仅传男/女，无性两派皆拒）
    }
    //检查是否已经学得
    int index = -1;
    for (int i = 0; i < ROLE_MAGIC_COUNT; i++)
    {
        if (MagicID[i] == magic_id)
        {
            if (MagicLevel[i] / 100 < MAX_MAGIC_LEVEL_INDEX)
            {
                MagicLevel[i] += 100;
                return 0;
            }
            else
            {
                return -2;    //满级
            }
        }
        //记录最靠前的空位
        if (MagicID[i] <= 0 && index == -1)
        {
            index = i;
        }
    }

    if (index < 0)
    {
        return -3;    //若进行到此index为负，表示武学栏已满
    }
    else
    {
        //增加武学
        MagicID[index] = magic_id;
        MagicLevel[index] = 0;
        return 0;
    }
}

//武功的性别限制：2026-12-06 起两级**叠加**，都须满足——magic 表「性别限制」列（武功级，-1 不限 / 0 男 / 1 女，
//门派武功也可单门设限，如古墓 狂潮心法仅男 / 玉女心经仅女）+ 门派武功（Sect>=0）再看 sect 表「性别限制」
//（少林仅男/峨嵋仅女，两派对无性一律拒）。叠加而非覆盖：单门武功填值打不开门派已有的限制
bool Role::canLearnMagicBySexual(Magic* m)
{
    if (!m) { return true; }
    if (m->NeedSexual >= 0 && Sexual != m->NeedSexual) { return false; }
    if (m->Sect >= 0)
    {
        if (auto s = Save::getInstance()->getSect(m->Sect); s && s->NeedSexual >= 0) { return Sexual == s->NeedSexual; }
    }
    return true;
}

bool Role::canLearnMagicBySexual(int magic_id)
{
    return canLearnMagicBySexual(Save::getInstance()->getMagic(magic_id));
}

//对某种异常状态是否免疫（2026-12-06）：所会武功里任一门的 magic「免疫状态」位图含该状态的位
//（1麻痹 2烧伤 4混乱 8冰冻；中毒无位）。如 #222 金烏刀法 = 8，学会即对冰冻免疫
bool Role::isImmuneToBattleStatus(int type)
{
    static constexpr int BITS[6] = { 0, 1, 0, 2, 4, 8 };    //下标 = 附加状态类型
    if (type < 1 || type > 5 || BITS[type] == 0) { return false; }
    for (int k = 0; k < ROLE_MAGIC_COUNT; k++)
    {
        if (MagicID[k] <= 0) { continue; }
        if (auto m = Save::getInstance()->getMagic(MagicID[k]); m && (m->ImmuneStatus & BITS[type])) { return true; }
    }
    return false;
}

bool Role::canPracticeBySexual(Item* i)
{
    if (isCastrateBook(i)) { return Sexual == 0; }    //自宫秘籍仅男可修（已自宫者不可再修）
    if (i && i->MagicID > 0) { return canLearnMagicBySexual(i->MagicID); }
    return true;
}

bool Role::isCastrateBook(Item* i)
{
    return i && i->ItemType == 2 && (i->ID == 78 || i->ID == 93);
}

//属性型秘籍：不关联武功且可修炼的秘籍，每名角色只能修成一次
static bool isAttributeBook(const Item* i)
{
    return i && i->ItemType == 2 && i->MagicID <= 0 && i->NeedExp >= 0;
}

//属性型秘籍的位图下标：全部属性型秘籍按编号排序的序号；非属性型或超出位宽返回 -1
//shortcut: 单 int 位图最多 31 本（现 22 本），超出需改为数组
static int attributeBookIndex(Item* i)
{
    if (!isAttributeBook(i))
    {
        return -1;
    }
    int index = 0;
    for (int id = 0; Save::getInstance()->getItem(id); id++)
    {
        auto item = Save::getInstance()->getItem(id);
        if (isAttributeBook(item))
        {
            if (item->ID == i->ID)
            {
                return index < 31 ? index : -1;
            }
            index++;
        }
    }
    return -1;
}

//某人是否可以使用某物品
//原分类：0剧情，1装备，2秘笈，3药品，4暗器
bool Role::canUseItem(Item* i)
{
    if (i == nullptr)
    {
        return false;
    }
    if (i->ItemType == 0)
    {
        //剧情类无人可以使用
        return false;
    }
    else if (i->ItemType == 1 || i->ItemType == 2)
    {
        if (!canEquipByLimit(i))
        {
            return false;    //「装备限制」位图（收服野怪）：蜘蛛什么都不能装备，鱷魚只能防具，雪怪武器防具
        }
        if (!canPracticeBySexual(i))
        {
            return false;    //性别不符：女/无性修不得自宫秘籍，门派武功秘籍只传本门性别
        }
        //若有相关武学，满级则为假，未满级为真
        //若已经学满武学，则为假
        //此处注意，如果有可制成物品的秘籍，则武学满级之后不会再制药了，请尽量避免这样的设置
        if (i->MagicID > 0)
        {
            int level = getMagicLevelIndex(i->MagicID);
            if (level >= 0 && level < MAX_MAGIC_LEVEL_INDEX)
            {
                return true;
            }
            if (level < 0 && getLearnedMagicCount() == ROLE_MAGIC_COUNT)
            {
                return false;
            }
            if (level == MAX_MAGIC_LEVEL_INDEX)
            {
                return false;
            }
        }

        if (i->ItemType == 2)
        {
            //属性型秘籍修成过则不可再修
            if (hasPracticedBook(i))
            {
                return false;
            }
            //内力属性判断
            if ((MPType == 0 || MPType == 1) && (i->NeedMPType == 0 || i->NeedMPType == 1))
            {
                if (MPType != i->NeedMPType)
                {
                    return false;
                }
            }
            //有仅适合人物，直接判断
            if (i->OnlySuitableRole >= 0)
            {
                return i->OnlySuitableRole == ID;
            }
        }

        //判断某个属性是否适合
        auto test = [](int v, int v_need) -> bool
        {
            if (v_need > 0 && v < v_need)
            {
                return false;
            }
            if (v_need < 0 && v > -v_need)
            {
                return false;
            }
            return true;
        };

        //上面的判断未确定则进入下面的判断链
        return test(Attack, i->NeedAttack)
            && test(Speed, i->NeedSpeed)
            && test(Medicine, i->NeedMedicine)
            && test(UsePoison, i->NeedUsePoison)
            && test(Detoxification, i->NeedDetoxification)
            && test(Fist, i->NeedFist)
            && test(Sword, i->NeedSword)
            && test(Knife, i->NeedKnife)
            && test(Unusual, i->NeedUnusual)
            && test(HiddenWeapon, i->NeedHiddenWeapon)
            && test(MaxMP, i->NeedMP)
            && test(IQ, i->NeedIQ);
    }
    else if (i->ItemType == 3)
    {
        //药品类所有人可以使用
        return true;
    }
    else if (i->ItemType == 4)
    {
        return true;
    }
    return false;
}

//使用物品时属性变化
void Role::useItem(Item* i)
{
    if (i == nullptr)
    {
        return;
    }
    //属性型秘籍修成即止，任何调用路径都不再叠加加成
    if (hasPracticedBook(i))
    {
        return;
    }
    PhysicalPower += i->AddPhysicalPower;
    HP += i->AddHP;
    MaxHP += i->AddMaxHP;
    MP += i->AddMP;
    MaxMP += i->AddMaxMP;

    Poison += i->AddPoison;

    Medicine += i->AddMedicine;
    Detoxification += i->AddDetoxification;
    UsePoison += i->AddUsePoison;

    Attack += i->AddAttack;
    Defence += i->AddDefence;
    Speed += i->AddSpeed;

    Fist += i->AddFist;
    Sword += i->AddSword;
    Knife += i->AddKnife;
    Unusual += i->AddUnusual;
    HiddenWeapon += i->AddHiddenWeapon;

    Knowledge += i->AddKnowledge;
    Morality += i->AddMorality;
    AntiPoison += i->AddAntiPoison;
    AttackWithPoison += i->AddAttackWithPoison;

    if (i->ChangeMPType == 2)
    {
        MPType = 2;
    }
    if (i->AddAttackTwice)
    {
        AttackTwice = 1;
    }

    int need_item_exp = getFinishedExpForItem(i);
    if (ExpForItem >= need_item_exp)
    {
        learnMagic(i->MagicID);
        ExpForItem -= need_item_exp;
        if (isAttributeBook(i))
        {
            //修成后脱手，秘籍可传给下一人
            markPracticedBook(i);
            if (i->User == ID)
            {
                i->User = -1;
            }
            if (PracticeItem == i->ID)
            {
                PracticeItem = -1;
            }
        }
    }

    limit();
}

//升级的属性变化
void Role::levelUp()
{
    Exp -= level_up_list()[Level - 1];
    Level++;
    RandomDouble rand;
    PhysicalPower = Role::getMaxValue()->PhysicalPower;
    MaxHP += IncLife * 3 + rand.rand_int(6);
    HP = MaxHP;
    MaxMP += 20 + rand.rand_int(6);
    MP = MaxMP;

    Hurt = 0;
    Poison = 0;

    Attack += rand.rand_int(7);
    Speed += rand.rand_int(7);
    Defence += rand.rand_int(7);

    auto check_up = [&](int& value, int limit, int max_inc) -> void
    {
        if (value > limit)
        {
            value += 1 + rand.rand_int(max_inc);
        }
    };

    check_up(Medicine, 0, 3);
    check_up(Detoxification, 0, 3);
    check_up(UsePoison, 0, 3);

    check_up(Fist, 10, 3);
    check_up(Sword, 10, 3);
    check_up(Knife, 10, 3);
    check_up(Unusual, 10, 3);
    check_up(HiddenWeapon, 10, 3);

    limit();
}

//是否可以升级
bool Role::canLevelUp()
{
    if (Level >= 1 && Level <= getMaxValue()->Level)
    {
        if (Exp >= getLevelUpExp(Level))
        {
            return true;
        }
    }
    return false;
}

int Role::getLevelUpExp(int level)
{
    if (level <= 0 || level >= getMaxValue()->Level)
    {
        return INT_MAX;
    }
    return level_up_list()[level - 1];
}

//巨蟒化形：25 级起换人形形象。readFightFrame 只在 FightFrame[0] < 0 时才重读战斗包的 fightframe.txt，
//人形包的帧数与原包不同，换包后必须清缓存（缓存只在运行态，不落存档）
bool Role::tryPythonTransform()
{
    if (ID != PYTHON_ID || Level < PYTHON_HUMAN_LEVEL || HeadID != PYTHON_HEAD) { return false; }
    HeadID = PYTHON_HUMAN_HEAD;
    FightFrame[0] = -1;
    return true;
}

//物品经验值是否足够
bool Role::canFinishedItem()
{
    auto item = Save::getInstance()->getItem(PracticeItem);
    if (ExpForItem >= getFinishedExpForItem(item))
    {
        return true;
    }
    return false;
}

//修炼物品所需经验
int Role::getFinishedExpForItem(Item* i)
{
    //无经验设定物品不可修炼
    if (i == nullptr || i->ItemType != 2 || i->NeedExp < 0)
    {
        return INT_MAX;
    }

    int multiple = 7 - IQ / 15;
    if (multiple <= 0)
    {
        multiple = 1;
    }

    //有关联武学的，如已满级则不可修炼
    if (i->MagicID > 0)
    {
        int magic_level_index = getMagicLevelIndex(i->MagicID);
        if (magic_level_index == MAX_MAGIC_LEVEL_INDEX)
        {
            return INT_MAX;
        }
        //初次修炼和从1级升到2级的是一样的
        if (magic_level_index > 0)
        {
            multiple *= magic_level_index;
        }
    }
    //属性型秘籍修成过则不可再修
    if (hasPracticedBook(i))
    {
        return INT_MAX;
    }
    return i->NeedExp * multiple;
}

//是否已修成过该属性型秘籍
bool Role::hasPracticedBook(Item* i)
{
    int index = attributeBookIndex(i);
    return index >= 0 && ((PracticedBookMask >> index) & 1) != 0;
}

void Role::markPracticedBook(Item* i)
{
    int index = attributeBookIndex(i);
    if (index >= 0)
    {
        PracticedBookMask |= 1 << index;
    }
}

bool Role::canEquipByLimit(Item* i)
{
    if (i == nullptr || EquipLimit < 0) { return true; }
    int bit = 0;
    if (i->ItemType == 1)
    {
        bit = i->EquipType == 0 ? 1 : 2;    //装备类：0 武器，其余按防具
    }
    else if (i->ItemType == 2)
    {
        bit = 4;
    }
    return bit == 0 || (EquipLimit & bit) != 0;
}

void Role::randomizeInitialStats()
{
    RandomDouble r;
    MaxHP = 25 + r.rand_int(26);
    HP = MaxHP;
    MaxMP = 25 + r.rand_int(26);
    MP = MaxMP;
    MPType = r.rand_int(2);
    IncLife = 1 + r.rand_int(10);
    Attack = 25 + r.rand_int(6);
    Speed = 25 + r.rand_int(6);
    Defence = 25 + r.rand_int(6);
    Medicine = 25 + r.rand_int(6);
    UsePoison = 25 + r.rand_int(6);
    Detoxification = 25 + r.rand_int(6);
    Fist = 25 + r.rand_int(6);
    Sword = 25 + r.rand_int(6);
    Knife = 25 + r.rand_int(6);
    Unusual = 25 + r.rand_int(6);
    HiddenWeapon = 25 + r.rand_int(6);
    IQ = 1 + r.rand_int(100);
    for (auto& e : EquipMagic)
    {
        e = MagicID[0];
    }
}

void Role::resetAsNewPet()
{
    releaseEquip();
    for (auto& level : MagicLevel)
    {
        level = 0;    //专属武功回到 1 级
    }
    Level = 1;
    Exp = 0;
    Hurt = 0;
    Poison = 0;
    if (ID == PYTHON_ID && HeadID != PYTHON_HEAD)    //化形过的巨蟒被放生后再收：从头修起，形象还原成蛇
    {
        HeadID = PYTHON_HEAD;
        FightFrame[0] = -1;
    }
    randomizeInitialStats();    //末尾把四个装备武功槽设为第 1 门所会武功（即专属武功）
}

void Role::releaseEquip()
{
    auto save = Save::getInstance();
    for (int id : { Equip0, Equip1, PracticeItem })
    {
        if (auto item = save->getItem(id))
        {
            item->User = -1;
        }
    }
    Equip0 = Equip1 = PracticeItem = -1;
}

void Role::equip(Item* i)
{
    if (i == nullptr)
    {
        return;
    }

    auto r0 = Save::getInstance()->getRole(i->User);
    auto book = Save::getInstance()->getItem(PracticeItem);
    auto equip0 = Save::getInstance()->getItem(Equip0);
    auto equip1 = Save::getInstance()->getItem(Equip1);

    if (this == r0)
    {
        return;
    }

    i->User = ID;

    if (i->ItemType == 2)
    {
        //秘籍
        if (book)
        {
            book->User = -1;
        }
        PracticeItem = i->ID;
        if (r0)
        {
            r0->PracticeItem = -1;
        }
    }
    if (i->ItemType == 1)
    {
        if (i->EquipType == 0)
        {
            if (equip0)
            {
                equip0->User = -1;
            }
            Equip0 = i->ID;
            if (r0)
            {
                r0->Equip0 = -1;
            }
        }
        if (i->EquipType == 1)
        {
            if (equip1)
            {
                equip1->User = -1;
            }
            Equip1 = i->ID;
            if (r0)
            {
                r0->Equip1 = -1;
            }
        }
    }
}

//医疗的效果
int Role::medicine(Role* r2)
{
    if (r2 == nullptr)
    {
        return 0;
    }
    auto temp = r2->HP;
    r2->HP += Medicine;
    GameUtil::clamp_int(r2->HP, 0, r2->MaxHP);
    return r2->HP - temp;
}

//解毒
//注意这个返回值通常应为负
int Role::detoxification(Role* r2)
{
    if (r2 == nullptr)
    {
        return 0;
    }
    auto temp = r2->Poison;
    r2->Poison -= Detoxification / 3;
    GameUtil::clamp_int(r2->Poison, 0, Role::getMaxValue()->Poison);
    return r2->Poison - temp;
}

//用毒
int Role::usePoison(Role* r2)
{
    if (r2 == nullptr)
    {
        return 0;
    }
    auto temp = r2->Poison;
    r2->Poison += UsePoison / 3;
    GameUtil::clamp_int(r2->Poison, 0, Role::getMaxValue()->Poison);
    return r2->Poison - temp;
}

void Role::setMaxValue()
{
    auto role = getMaxValue();
#define GET_VALUE_INT(v, default_v) \
    do { \
        role->v = GameUtil::getInstance()->getInt("constant", #v, default_v); \
        LOG("{} = {}\n", #v, role->v); \
    } while (0)

    LOG("Max values of roles: \n");

    GET_VALUE_INT(Level, 30);
    GET_VALUE_INT(HP, 999);
    GET_VALUE_INT(MP, 999);
    GET_VALUE_INT(PhysicalPower, 100);

    GET_VALUE_INT(Poison, 100);

    GET_VALUE_INT(Attack, 100);
    GET_VALUE_INT(Defence, 100);
    GET_VALUE_INT(Speed, 100);

    GET_VALUE_INT(Medicine, 100);
    GET_VALUE_INT(UsePoison, 100);
    GET_VALUE_INT(Detoxification, 100);
    GET_VALUE_INT(AntiPoison, 100);

    GET_VALUE_INT(Fist, 100);
    GET_VALUE_INT(Sword, 100);
    GET_VALUE_INT(Knife, 100);
    GET_VALUE_INT(Unusual, 100);
    GET_VALUE_INT(HiddenWeapon, 100);

    GET_VALUE_INT(Knowledge, 100);
    GET_VALUE_INT(Morality, 100);
    GET_VALUE_INT(AttackWithPoison, 100);
    GET_VALUE_INT(Fame, 999);
    GET_VALUE_INT(IQ, 100);

    GET_VALUE_INT(Exp, 99999);

    LOG("\n");

#undef GET_VALUE_INT
}

void Role::setLevelUpList()
{
    auto str = filefunc::readFileToString(GameUtil::PATH() + "list/levelup.txt");
    level_up_list() = strfunc::findNumbers<int>(str);
    if (level_up_list().size() < Role::getMaxValue()->Level)
    {
        level_up_list().resize(Role::getMaxValue()->Level, 60000);
    }
}

//设置某个事件的坐标，在一些MOD里面此语句有错误
void SubMapEvent::setPosition(int x, int y, SubMapInfo* submap_record)
{
    if (x < -1)
    {
        x = X_;
    }
    if (y < -1)
    {
        y = Y_;
    }
    auto index = submap_record->EventIndex(X_, Y_);
    submap_record->EventIndex(X_, Y_) = -1;
    if (x < 0 || y < 0)
    {
        X_ = -1;
        Y_ = -1;
        return;    //从地图上清除
    }
    X_ = x;
    Y_ = y;
    submap_record->EventIndex(X_, Y_) = index;
}

int Magic::calMaxLevelIndexByMP(int mp, int max_level)
{
    auto limit = [&](int v, int v1, int v2)
    {
        if (v < v1)
        {
            v = v1;
        }
        if (v > v2)
        {
            v = v2;
        }
        return v;
    };
    max_level = limit(max_level, 0, MAX_MAGIC_LEVEL_INDEX);
    if (NeedMP <= 0)
    {
        return max_level;
    }
    int level = limit(mp / (NeedMP * 2) * 2 - 1, 0, max_level);
    return level;
}

int Item::MoneyItemID = 174;
int Item::CompassItemID = 182;

void Role::resetBattleInfo()
{
    Role r0;
    static_cast<RoleSave&>(r0) = static_cast<const RoleSave&>(*this);
    *this = r0;
}

bool Item::isCompass()
{
    return ID == CompassItemID;
}

void Item::setSpecialItems()
{
#define GET_VALUE_INT(v) \
    do { \
        Item::v = GameUtil::getInstance()->getInt("constant", #v, Item::v); \
        LOG("{} = {}\n", #v, Item::v); \
    } while (0)

    GET_VALUE_INT(MoneyItemID);
    GET_VALUE_INT(CompassItemID);

#undef GET_VALUE_INT
}
