
#pragma once

// PlayerObject hook that attaches and updates accessories.

class $modify(AccessoriesPlayerObject, PlayerObject) {
    struct Fields {
        AccessoryContainer* m_accFront1 = nullptr;
        AccessoryContainer* m_accBack1 = nullptr;
        AccessoryContainer* m_accFront2 = nullptr;
        AccessoryContainer* m_accBack2 = nullptr;
        std::string m_lastMode;
    };

    std::string getCurrentModeKey() {
        if (m_isShip) return "ship";
        if (m_isBird) return "ufo";
        if (m_isBall) return "ball";
        if (m_isDart) return "wave";
        if (m_isRobot) return "robot";
        if (m_isSpider) return "spider";
        if (m_isSwing) return "swing";

        return "cube";
    }

    void update(float dt) {
        PlayerObject::update(dt);

        std::string mode = getCurrentModeKey();
        bool isSecondPlayer = isThisPlayer2();

        AccessoryContainer*& front =
            isSecondPlayer ? m_fields->m_accFront2 : m_fields->m_accFront1;

        AccessoryContainer*& back =
            isSecondPlayer ? m_fields->m_accBack2 : m_fields->m_accBack1;

        if (!front) {
            front = AccessoryContainer::create(isSecondPlayer ? 2 : 1);
            this->addChild(front, 1000);
        }

        if (!back) {
            back = AccessoryContainer::create(isSecondPlayer ? 2 : 1);
            this->addChild(back, -1000);
        }

        if (mode != m_fields->m_lastMode) {
            front->rebuildForMode(mode, true);
            back->rebuildForMode(mode, false);
            m_fields->m_lastMode = mode;
        }

        // Get the current visual sprite rotation.
        auto visualRotation = [&]() -> float {
            CCSprite* sprite = nullptr;

            if (mode == "cube" && m_iconSprite)
                sprite = m_iconSprite;
            else if ((mode == "ship" || mode == "jetpack") && m_vehicleSprite)
                sprite = m_vehicleSprite;
            else if (mode == "ufo" && m_birdVehicle)
                sprite = m_birdVehicle;
            else if (mode == "robot" && m_robotSprite)
                sprite = m_robotSprite;
            else if (mode == "spider" && m_spiderSprite)
                sprite = m_spiderSprite;
            else if (m_iconSprite)
                sprite = m_iconSprite;
            else if (m_vehicleSprite)
                sprite = m_vehicleSprite;

            return sprite ? sprite->getRotation() : 0.f;
        };

        float parentRotation = this->getRotation();
        float extraVisualRotation = visualRotation();

        // Normalize angle.
        while (extraVisualRotation > 180.f)
            extraVisualRotation -= 360.f;

        while (extraVisualRotation < -180.f)
            extraVisualRotation += 360.f;

        // Apply rotation independently for each accessory part.
        front->applyPlayerRotation(extraVisualRotation, parentRotation);
        back->applyPlayerRotation(extraVisualRotation, parentRotation);

        // Horizontal mirroring.
        bool flyingMode =
            mode == "ship" ||
            mode == "ufo" ||
            mode == "jetpack" ||
            mode == "robot" ||
            mode == "spider";

        bool upsideDown = m_isUpsideDown;

        float mirrorX = 1.f;

        if (!flyingMode && upsideDown)
            mirrorX *= -1.f;

        if (m_isGoingLeft)
            mirrorX *= -1.f;

        front->setScaleX(mirrorX);
        back->setScaleX(mirrorX);

        front->setPosition({ 0.f, 0.f });
        back->setPosition({ 0.f, 0.f });
    }

    bool isThisPlayer2() {
        auto gjbgl = GJBaseGameLayer::get();
        return gjbgl && gjbgl->m_player2 == this;
    }
};
