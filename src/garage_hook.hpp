#pragma once

// Garage button hook that opens the Accessories popup.

// =============================================================================================
//  GJGarageLayer hook — this is the real "Icon Kit" screen (accessible from the main menu),
//  where the player picks their cube/ship/etc. icons. There is no separate "IconSelectorPopup"
//  class in the 2.208 bindings; the whole icon-selection UI, including the mode tabs, lives in
//  this one full-screen layer. We add a button in the bottom-right corner of the screen.
// =============================================================================================
class $modify(AccessoriesGarageLayer, GJGarageLayer) {
    bool init() {
        if (!GJGarageLayer::init()) return false;

        // Use a flat color layer for the button background to avoid texture-loading dependencies.
        auto btnBg = circleButtonSprite({ 55, 175, 205 }, 0.58f, true);
        if (!btnBg) return true;
        auto btnLabel = CCLabelBMFont::create("ACC", "bigFont.fnt");
        btnLabel->setScale(0.25f);
        btnLabel->setPosition({ btnBg->getContentSize().width / 2.f, btnBg->getContentSize().height / 2.f });
        btnBg->addChild(btnLabel);

        auto openBtn = CCMenuItemSpriteExtra::create(
            btnBg,
            this,
            menu_selector(AccessoriesGarageLayer::onOpenAccessories)
        );

        // Anchored to the bottom-right of the visible area (not raw winSize) so it stays
        // on-screen regardless of aspect ratio.
        auto director = CCDirector::sharedDirector();
        auto visibleSize = director->getVisibleSize();
        auto visibleOrigin = director->getVisibleOrigin();
        auto menu = CCMenu::create();
        menu->addChild(openBtn);
        menu->setPosition({ visibleOrigin.x + visibleSize.width - 30.f, visibleOrigin.y + 30.f });
        menu->setZOrder(200);
        this->addChild(menu, 200);

        return true;
    }

    void onOpenAccessories(CCObject* sender) {
        AccessoriesPopup::create()->show();
    }
};
