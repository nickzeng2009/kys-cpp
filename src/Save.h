#pragma once
#include "GameUtil.h"
#include "SQLite3Wrapper.h"
#include "Types.h"
#include <map>
#include <vector>

struct ItemList
{
    int ItemID = -1, Count = 0;
};

class Save
{
public:
    //此处为全局数据，载入和保存使用，必须放在类开头，按照顺序，否则自己看着办
    int InShip, InSubMap, MainMapX, MainMapY, SubMapX, SubMapY, FaceTowards, ShipX, ShipY, ShipX1, ShipY1, Encode;
    int Team[TEAMMATE_COUNT];
    ItemList Items[ITEM_IN_BAG_COUNT];

private:
    //缓冲区，无他用
    int buffer_[100];

    int sdata_length_ = sizeof(MAP_INT) * SUBMAP_LAYER_COUNT * SUBMAP_COORD_COUNT * SUBMAP_COORD_COUNT;
    int ddata_length_ = sizeof(SubMapEvent) * SUBMAP_EVENT_COUNT;

public:
    Save();
    ~Save();

    bool load(int num);
    bool save(int num);

    // 帮助网络交流
    void resetRData(const std::vector<RoleSave>& newData);

    static Save* getInstance()
    {
        static Save s;
        return &s;
    }

    std::string getFilename(int i, char c);
    bool checkSaveFileExist(int num);

private:
    //注意在读取之后，offset比length尾部会多一个元素，该值即总长度
    std::vector<int> offset_, length_;

    //这里实际保存所有数据
    std::vector<Role> roles_mem_;
    std::vector<Magic> magics_mem_;
    std::vector<Item> items_mem_;
    std::vector<SubMapInfo> submap_infos_mem_;
    std::vector<Shop> shops_mem_;
    std::vector<Sect> sects_mem_;

    //下面保存的是指针，大部分时候使用
    std::vector<Role*> roles_;
    std::vector<Magic*> magics_;
    std::vector<Item*> items_;
    std::vector<SubMapInfo*> submap_infos_;
    std::vector<Shop*> shops_;
    std::vector<Sect*> sects_;

    //按「编号」的稀疏索引（空洞为 nullptr）：get*() 用它，不依赖物理行序——ccjh 扩展段有编号空洞与乱序
    std::vector<Role*> roles_by_id_;
    std::vector<Magic*> magics_by_id_;
    std::vector<Item*> items_by_id_;
    std::vector<SubMapInfo*> submap_infos_by_id_;
    std::vector<Sect*> sects_by_id_;

    std::map<std::string, Role*> roles_by_name_;
    std::map<std::string, Item*> items_by_name_;
    std::map<std::string, Magic*> magics_by_name_;
    std::map<std::string, SubMapInfo*> submap_infos_by_name_;

    template <class T>
    void setSavePointer(std::vector<T>& v, int size)
    {
        for (auto& i : v)
        {
            i.save_ = this;
        }
    }

    template <class T>
    void toPtrVector(std::vector<T>& v, std::vector<T*>& v_ptr)
    {
        v_ptr.clear();
        for (auto& i : v)
        {
            v_ptr.push_back(&i);
        }
    }

    //按 ID 建稀疏索引：负 ID 跳过，重复 ID 保留首个并报错（存盘污染行会出现，清洗后不再有）
    template <class T>
    void buildById(const std::vector<T*>& dense, std::vector<T*>& by_id)
    {
        by_id.clear();
        int max_id = -1;
        for (auto p : dense)
        {
            max_id = (std::max)(max_id, p->ID);
        }
        by_id.resize(max_id + 1, nullptr);
        for (auto p : dense)
        {
            if (p->ID < 0)
            {
                LOG("Save: 编号为负，跳过 {}\n", p->Name);
                continue;
            }
            if (by_id[p->ID] != nullptr)
            {
                LOG("Save: 编号 {} 重复（{} / {}），保留首个\n", p->ID, by_id[p->ID]->Name, p->Name);
                continue;
            }
            by_id[p->ID] = p;
        }
    }

public:
    void updateAllPtrVector();

public:
    Role* getRole(int i)
    {
        if (i < 0 || i >= roles_by_id_.size())
        {
            return nullptr;
        }
        return roles_by_id_[i];
    }
    Magic* getMagic(int i)
    {
        if (i <= 0 || i >= magics_by_id_.size())
        {
            return nullptr;
        }
        return magics_by_id_[i];
    }    //0号武功无效
    Item* getItem(int i)
    {
        if (i < 0 || i >= items_by_id_.size())
        {
            return nullptr;
        }
        return items_by_id_[i];
    }
    SubMapInfo* getSubMapInfo(int i)
    {
        if (i < 0 || i >= submap_infos_by_id_.size())
        {
            return nullptr;
        }
        return submap_infos_by_id_[i];
    }
    Shop* getShop(int i)
    {
        if (i < 0 || i >= shops_.size())    //商店表无编号列，按行序
        {
            return nullptr;
        }
        return shops_[i];
    }
    Sect* getSect(int i)
    {
        if (i < 0 || i >= (int)sects_by_id_.size()) { return nullptr; }
        return sects_by_id_[i];
    }
    size_t getSectCount() { return sects_.size(); }

    Role* getTeamMate(int i);
    int getTeamMateID(int i) { return Team[i]; }

    Item* getItemByBagIndex(int i);
    int getItemCountByBagIndex(int i);
    int getItemCountInBag(Item* item);
    std::vector<std::tuple<Item*, int>> getAvailableEquipItems();

    int getItemCountInBag(int item_id);
    int getMoneyCountInBag();

    void makeMaps();    //按名称建映射（ID 保持为「编号」列的值，不再覆写为行序）

    // 门派归属是配置而非存档状态（2026-11-30）：读档后用模板 0.zip 的 magic.门派 按编号覆盖
    static const std::map<int, int>& templateMagicSect();    //模板 编号→门派，首次调用读一次；模板不可读/缺列返回空表
    void applyTemplateMagicSect();
    // 武功性别限制同为配置（2026-12-03）：与门派列同在 applyTemplateMagicSect 里按模板收敛
    static const std::map<int, int>& templateMagicNeedSexual();

    Role* getRoleByName(std::string name) { return roles_by_name_[name]; }
    Magic* getMagicByName(std::string name) { return magics_by_name_[name]; }
    Item* getItemByName(std::string name) { return items_by_name_[name]; }
    SubMapInfo* getSubMapRecordByName(std::string name) { return submap_infos_by_name_[name]; }

    Magic* getRoleLearnedMagic(Role* r, int i);
    int getRoleLearnedMagicLevelIndex(Role* r, Magic* m);

    const std::vector<Role*>& getRoles() { return roles_; }
    const std::vector<Magic*>& getMagics() { return magics_; }
    const std::vector<Item*>& getItems() { return items_; }
    const std::vector<SubMapInfo*>& getSubMapInfos() { return submap_infos_; }
    const std::vector<Shop*>& getShops() { return shops_; }

public:
    int MaxLevel = 30;
    int MaxHP = 999;
    int MaxMP = 999;
    int MaxPhysicalPower = 100;

    int MaxPosion = 100;

    int MaxAttack = 100;
    int MaxDefence = 100;
    int MaxSpeed = 100;

    int MaxMedicine = 100;
    int MaxUsePoison = 100;
    int MaxDetoxification = 100;
    int MaxAntiPoison = 100;

    int MaxFist = 100;
    int MaxSword = 100;
    int MaxKnife = 100;
    int MaxUnusual = 100;
    int MaxHiddenWeapon = 100;

    int MaxKnowledge = 100;
    int MaxMorality = 100;
    int MaxAttackWithPoison = 100;
    int MaxFame = 999;
    int MaxIQ = 100;

    int MaxExp = 99999;

    void loadSaveValues() {}

    int DB_SD = 0;    //使用数据库保存SD数据，0-不使用，1-使用，这个功能看起来不是很有必要

    int ZIP_SAVE = 0;    //使用压缩保存数据，0-不使用，1-使用

public:
    struct BaseInfo
    {
        int InShip, InSubMap, MainMapX, MainMapY, SubMapX, SubMapY, FaceTowards, ShipX, ShipY, ShipX1, ShipY1, Encode;
        int Team[TEAMMATE_COUNT];
    };

public:
    void saveRToDB(SQLite3Wrapper& db);
    void loadRFromDB(SQLite3Wrapper& db);

    void runSql(const std::string& cmd);

    void setZipSave(int v)
    {
        ZIP_SAVE = v;
    }
};
