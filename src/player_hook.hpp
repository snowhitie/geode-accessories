#pragma once

// PlayerObject hook that attaches and updates accessories.

// =============================================================================================
//  PlayerObject hook — attaches + updates the accessory container every frame.
// =============================================================================================
class $modify(AccessoriesPlayerObject, PlayerObject) {
    struct Fields {
        AccessoryContainer* m_accFront1 = nullptr; // player 1 (or the only player), in front of the icon
        AccessoryContainer* m_accBack1 = nullptr;  // player 1, behind the icon
        AccessoryContainer* m_accFront2 = nullptr; // player 2, in front of the icon
        AccessoryContainer* m_accBack2 = nullptr;  // player 2, behind the icon
        std::string m_lastMode;
    };

    // NOTE: We intentionally do NOT hook init() here. PlayerObject::init's exact parameter list
    // varies across binding sets and guessing it wrong is a hard compile error (as you just saw).
    // We don't actually need it: the accessory containers are created lazily the first time
    // update() runs for a given PlayerObject instance (see below), which covers every spawn/
    // respawn/practice-mode-reset path without needing to know init()'s signature at all.

    // Best-effort gamemode key detection. See file header note (1) if these member names don't
    // match your Bindings.hpp.
    std::string getCurrentModeKey() {
        if (m_isShip) return "ship";
        if (m_isBird) return "ufo";
        if (m_isBall) return "ball";
        if (m_isDart) return "wave";
        if (m_isRobot) return "robot";
        if (m_isSpider) return "spider";
        if (m_isSwing) return "swing";
        // jetpack in modern GD shares the ship flag in some binding sets; if your build
        // distinguishes it with its own flag (e.g. m_isJetpack), add it above this line.
        return "cube";
    }

    void update(float dt) {
        PlayerObject::update(dt);

        // Only the two players that actually exist in the level get accessories; this hook fires
        // for real PlayerObject instances that live inside PlayLayer / LevelEditorLayer / 2P
        // levels only — icon previews elsewhere in the game use SimplePlayer, not PlayerObject,
        // so requirement (1) — "only inside levels" — is satisfied automatically.
        std::string mode = getCurrentModeKey();
        bool isSecondPlayer = isThisPlayer2();

        AccessoryContainer*& front = isSecondPlayer ? m_fields->m_accFront2 : m_fields->m_accFront1;
        AccessoryContainer*& back = isSecondPlayer ? m_fields->m_accBack2 : m_fields->m_accBack1;

        if (!front) {
            front = AccessoryContainer::create(isSecondPlayer ? 2 : 1);
            // z = 1000: comfortably above every sprite PlayerObject itself uses, so "front"
            // accessories always draw on top of the icon no matter which sub-sprites it has.
            this->addChild(front, 1000);
        }
        if (!back) {
            back = AccessoryContainer::create(isSecondPlayer ? 2 : 1);
            // z = -1000: comfortably below every sprite PlayerObject itself uses, so "back"
            // accessories always draw behind the icon. This is the actual fix for "back" not
            // working before — a single shared container could only order accessories against
            // each other, never against the icon's own sprites, since it was just one sibling
            // node at one fixed depth.
            this->addChild(back, -1000);
        }

        if (mode != m_fields->m_lastMode) {
            front->rebuildForMode(mode, true);
            back->rebuildForMode(mode, false);
            m_fields->m_lastMode = mode;
        }

        // Geometry Dash can rotate the visual icon sprites without rotating PlayerObject itself
        // (most noticeably while dashing through a Dash Orb). Accessories are direct children of
        // PlayerObject, so they would otherwise stay at the old angle. Compensate with the actual
        // live sprite rotation instead of guessing from dash state. This covers cube/ball/ship/UFO
        // and the other modes because the relevant visual sprite is read from PlayerObject.
        //
        // Lock Rotation is implemented by cancelling the PlayerObject's own world rotation too,
        // leaving the part upright on screen. The part's configured `rotation` remains applied by
        // the AccessoryPartNode itself.
        auto visualRotation = [&]() -> float {
            CCSprite* sprite = nullptr;
            if (mode == "cube" && m_iconSprite) sprite = m_iconSprite;
            else if ((mode == "ship" || mode == "jetpack") && m_vehicleSprite) sprite = m_vehicleSprite;
            else if (mode == "ufo" && m_birdVehicle) sprite = m_birdVehicle;
            else if (mode == "robot" && m_robotSprite) sprite = m_robotSprite;
            else if (mode == "spider" && m_spiderSprite) sprite = m_spiderSprite;
            else if (m_iconSprite) sprite = m_iconSprite;
            else if (m_vehicleSprite) sprite = m_vehicleSprite;
            return sprite ? sprite->getRotation() : this->getRotation();
        };

        float parentRotation = this->getRotation();
        float extraVisualRotation = visualRotation() - parentRotation;

        // Keep the correction in a small range to avoid accumulating equivalent angles.
        while (extraVisualRotation > 180.f) extraVisualRotation -= 360.f;
        while (extraVisualRotation < -180.f) extraVisualRotation += 360.f;

        auto applyRotation = [&](AccessoryContainer* container, bool lock) {
            if (!container) return;
            container->setRotation(lock ? -parentRotation : extraVisualRotation);
        };

        // The containers are rebuilt only when the mode changes, so inspect the currently loaded
        // part configs here every frame and split the correction per part. A small helper on the
        // container handles the actual node rotations.
        auto mgr = AccessoryManager::get();
        front->applyLockRotation(mgr, mode);
        back->applyLockRotation(mgr, mode);
        front->applyPlayerRotation(extraVisualRotation, parentRotation, false);
        back->applyPlayerRotation(extraVisualRotation, parentRotation, false);

        // Horizontal mirror. Gravity/facing behavior remains unchanged from v1.0.0.
        bool flyingMode = (mode == "ship" || mode == "ufo" || mode == "jetpack" || mode == "robot" || mode == "spider");
        bool upsideDown = m_isUpsideDown;
        float mirrorX = 1.f;
        if (!flyingMode && upsideDown) mirrorX *= -1.f;
        if (m_isGoingLeft) mirrorX *= -1.f;
        front->setScaleX(mirrorX);
        back->setScaleX(mirrorX);

        front->setPosition({ 0.f, 0.f });
        back->setPosition({ 0.f, 0.f });
    }

    // Which of the two players (in 2P/dual mode) this PlayerObject instance represents. Real
    // check now (was previously hardcoded to always return player 1, which is why P1/P2 color
    // inversion never actually triggered for player 2): GJBaseGameLayer — the shared base of
    // PlayLayer and LevelEditorLayer — keeps m_player1/m_player2 pointers to the two player
    // objects; if `this` is the m_player2 instance, we're player 2.
    bool isThisPlayer2() {
        auto gjbgl = GJBaseGameLayer::get();
        return gjbgl && gjbgl->m_player2 == this;
    }
};
