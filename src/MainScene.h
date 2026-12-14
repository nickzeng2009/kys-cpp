#pragma once
#include "Cloud.h"
#include "Object.h"
#include "Scene.h"
#include "Types.h"

class MainScene : public Scene
{
public:
    MainScene();
    ~MainScene();

public:
    static std::shared_ptr<MainScene> getInstance();

    //大地图投放（人物 / 明雷）：清单 script/mainmap-npc.txt，每次进大地图重建，运行态不落盘
    //（设计见 doc/大地图NPC与明雷设计.md）。shortcut: Paper 大地图不支持，它的 draw / dealEvent 是独立实现
    struct MainMapNpc
    {
        enum Kind { Monster, Auto, Talk, Stand } kind = Stand;
        int x = -1, y = -1;
        TextureWarpper* tex = nullptr;        //装载时解析并缓存；图不存在则整行跳过
        double zoom = 1;                      //smap 站桩上大地图缩到 0.72
        int battle_or_event = -1;             //明雷 = 阵号，其余 = 事件号
        int cond_bit = -1, cond_value = 0;    //role 0「无用」位图条件，cond_bit < 0 = 恒出现
        bool triggered = false;               //auto 型：本次会话已自动拦过
    };
    std::vector<MainMapNpc> npcs_;
    void reloadMainMapNpcs();
    void requestInteract(MainMapNpc* npc);    //登记"要与这个条目交互"，等方向键松开后的那一帧才真正触发
    bool directionHeld();
    Point pending_interact_{ -1, -1 };        //待触发条目的坐标（<0 = 无）
    MainMapNpc* npcAt(int x, int y)
    {
        for (auto& npc : npcs_)
        {
            if (npc.x == x && npc.y == y) { return &npc; }
        }
        return nullptr;
    }

    MapSquare<Object> earth_layer_, surface_layer_, building_layer_;
    MapSquareInt build_x_layer_, build_y_layer_, entrance_layer_;
    bool data_readed_ = false;

    void divide2(MapSquareInt& m1, MapSquare<Object>& m);

    int MAN_PIC_COUNT = 7;        //单向主角图张数（首帧号见 Scene::playerWalkPic0，按主角性别选组）
    int REST_PIC_COUNT = 6;       //单向休息图张数（首帧号见 Scene::playerRestPic0）
    int SHIP_PIC_0 = 3715;        //初始船图
    int SHIP_PIC_COUNT = 4;       //单向船图张数
    int BEGIN_REST_TIME = 200;    //开始休息的时间
    int REST_INTERVAL = 15;       //休息图切换间隔

    int force_submap_ = -1;
    int force_submap_x_ = -1;
    int force_submap_y_ = -1;
    int force_event_ = -1;

    std::shared_ptr<CloudGroup> cloud_group_;

    virtual void draw() override;
    virtual void backRun() override;
    virtual void dealEvent(EngineEvent& e) override;
    virtual void onEntrance() override;
    virtual void onExit() override;
    virtual void onPressedCancel() override;

    void tryWalk(int x, int y);
    void setEntrance();

    virtual bool isBuilding(int x, int y);
    int isWater(int x, int y);

    virtual bool isOutScreen(int x, int y) override;
    virtual bool canWalk(int x, int y) override;

    bool checkEntrance(int x, int y, bool only_check = false);    //主地图主要是检测入口

    void forceEnterSubScene(int submap_id, int x, int y, int event = -1);    //在下一个事件循环会强制进入某场景，用于开始和读取存档

    bool inNorth() { return man_x_ + man_y_ <= 220; }
    int view_cloud_ = 0;
    int getViewCloud() { return view_cloud_; }

protected:
    bool usesSmoothWalking() const override { return true; }

    //大地图投放的内部动作
    void checkAutoNpcs();                       //主角走到新格时检查四邻的 auto 型
    void interactNpc(MainMapNpc* npc);          //明雷开战 / 人物触发事件
    void refreshNpcConditions();                //事件跑完后按条件移除
    int last_x_ = -1, last_y_ = -1;             //主角上一帧所在格（auto 型检测用）

};
