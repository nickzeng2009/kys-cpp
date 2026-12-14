#include "RandomRole.h"
#include "Random.h"
#include "GameUtil.h"

RandomRole::RandomRole()
{
    setShowButton(false);
    setShowRandomProperties(true);
    action_menu_ = std::make_shared<Menu>();
    action_menu_->setPosition(185, 675);
    action_menu_->setSize(270, 30);
    button_random_ = action_menu_->addChild<Button>(0, 0);
    button_random_->setText("隨機");
    button_ok_ = action_menu_->addChild<Button>(90, 0);
    button_ok_->setText("確定");
    button_cancel_ = action_menu_->addChild<Button>(180, 0);
    button_cancel_->setText("取消");
    addChild(action_menu_);
    head_ = addChild<Head>(-290, 100);
}

RandomRole::~RandomRole()
{
}

void RandomRole::onEntrance()
{
    randomizeRole();
    action_menu_->onEntrance();
}

void RandomRole::randomizeRole()
{
    if (role_ == nullptr)
    {
        return;
    }

    role_->randomizeInitialStats();    //与收服野怪共用同一套随机（Role::randomizeInitialStats）
}

void RandomRole::onPressedOK()
{
    int action = action_menu_->getResult();
    if (action < 0)
    {
        return;
    }

    action_menu_->setExit(false);
    action_menu_->setResult(-1);
    if (action == 0)
    {
        randomizeRole();
        action_menu_->onEntrance();
    }
    else if (action == 1)
    {
        exitWithResult(0);
    }
    else if (action == 2)
    {
        exitWithResult(-1);
    }
}

void RandomRole::draw()
{
    Engine::getInstance()->fillColor({ 0, 0, 0, 192 }, 0, 0, -1, -1);
    head_->setRole(role_);
    UIStatus::draw();
}
