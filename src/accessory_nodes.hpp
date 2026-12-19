#pragma once

// Accessory sprite nodes and front/back player containers.

// =============================================================================================
//  A single accessory-part sprite rendered on top of / behind a player icon.
//  PNGs are loaded explicitly through CCTextureCache from their absolute path,
//  avoiding missing-frame / checkerboard placeholders from sprite-frame lookup.
// =============================================================================================

// Loads a PNG from disk via CCSprite::create(path), which already goes through GD's texture
// cache internally. Wrapped so a failed load is logged with the exact path that failed, instead
// of silently producing nothing — makes it much faster to spot a typo'd/missing file on your end
// versus an actual mod bug.
static CCSprite* loadImageSprite(std::string const& filePath) {
    if (filePath.empty()) return nullptr;
    if (!winfs::fileExists(filePath)) {
        log::error("Accessories: PNG not found: {}", filePath);
        return nullptr;
    }

    // Do not use CCSprite::create(fullPath) here. Depending on the GD/cocos2d
    // texture-cache state, it can return a missing-texture placeholder even
    // when the PNG exists. Load the file explicitly into CCTextureCache and
    // create the sprite from the resulting texture instead.
    auto cache = CCTextureCache::sharedTextureCache();
    if (!cache) return nullptr;

    auto texture = cache->addImage(filePath.c_str(), false);
    if (!texture) {
        log::error("Accessories: failed to decode PNG: {}", filePath);
        return nullptr;
    }

    auto sprite = CCSprite::createWithTexture(texture);
    if (!sprite) {
        log::error("Accessories: failed to create CCSprite from texture: {}", filePath);
        return nullptr;
    }

    sprite->setAnchorPoint({ 0.5f, 0.5f });
    return sprite;
}

class AccessoryPartNode : public CCNode {
protected:
    CCSprite* m_base = nullptr;
    CCSprite* m_p1 = nullptr;
    CCSprite* m_p2 = nullptr;
    CCSprite* m_line = nullptr;
    CCSprite* m_glow = nullptr;

public:
    static AccessoryPartNode* create(AccessoryPartFiles const& files, bool invertColorsForP2) {
        auto ret = new AccessoryPartNode();
        if (ret && ret->init(files, invertColorsForP2)) {
            ret->autorelease();
            return ret;
        }
        delete ret;
        return nullptr;
    }

    bool init(AccessoryPartFiles const& files, bool invertColorsForP2) {
        if (!CCNode::init()) return false;
        m_partName = files.name;

        if (files.hasGlow()) {
            m_glow = loadImageSprite(files.glowPath);
            if (m_glow) { m_glow->setBlendFunc({ GL_SRC_ALPHA, GL_ONE }); addChild(m_glow, -1); }
        }
        if (files.hasP1()) {
            m_p1 = loadImageSprite(files.p1Path);
            if (m_p1) addChild(m_p1, 1);
        }
        if (files.hasP2()) {
            m_p2 = loadImageSprite(files.p2Path);
            if (m_p2) addChild(m_p2, 1);
        }
        if (files.hasSelfColor()) {
            m_base = loadImageSprite(files.selfColorPath);
            if (m_base) addChild(m_base, 0);
        }
        if (files.hasLine()) {
            m_line = loadImageSprite(files.linePath);
            if (m_line) addChild(m_line, 2);
        }

        // 2-player color inversion: _p1 becomes GameManager's second-player color1, and vice versa.
        auto gm = GameManager::get();
        if (gm) {
            ccColor3B c1 = gm->colorForIdx(gm->getPlayerColor());
            ccColor3B c2 = gm->colorForIdx(gm->getPlayerColor2());
            if (invertColorsForP2) std::swap(c1, c2);
            if (m_p1) m_p1->setColor(c1);
            if (m_p2) m_p2->setColor(c2);
        }

        return true;
    }

    void setLockRotation(bool locked) { m_lockRotation = locked; }
    void setBaseRotation(float rotation) { m_baseRotation = rotation; }
    void applyDynamicRotation(float extraVisualRotation, float parentRotation) {
        setRotation(m_baseRotation + (m_lockRotation ? -parentRotation : extraVisualRotation));
    }

    bool isLockRotation() const { return m_lockRotation; }

    bool matchesPart(std::string const& name) const { return m_partName == name; }

private:
    bool m_lockRotation = false;
    float m_baseRotation = 0.f;
    std::string m_partName;
};

// =============================================================================================
//  Accessory container attached to a live PlayerObject in a level.
// =============================================================================================
// IMPORTANT: "front"/"back" must be relative to the *player's own icon sprites*, not just
// relative to other accessories. A single container added to PlayerObject at one fixed z-order
// can only order its own children against EACH OTHER — it can never render below the icon's own
// sprites, no matter what z-order its children use internally, because the whole container is
// still just one sibling of the icon sprites at a single fixed depth. That was the actual bug:
// "Back" accessories only ever ended up behind *other accessories*, never behind the icon itself.
// The fix is two separate containers per player, added to PlayerObject at very different
// z-orders: one clearly ABOVE anything the icon itself uses, one clearly BELOW it.
class AccessoryContainer : public CCNode {
protected:
    int m_playerIndex = 1;

public:
    static AccessoryContainer* create(int playerIndex) {
        auto ret = new AccessoryContainer();
        if (ret && ret->init()) {
            ret->m_playerIndex = playerIndex;
            ret->autorelease();
            return ret;
        }
        delete ret;
        return nullptr;
    }

    // `wantFront` selects which half of the accessories this particular container instance is
    // responsible for — pass true when this container was added in front of the icon, false
    // when it was added behind it, and only matching parts get built into it.
    void rebuildForMode(std::string const& mode, bool wantFront) {
        removeAllChildren();
        auto mgr = AccessoryManager::get();
        int z = 0;

        for (auto& folder : mgr->folders()) {
            if (!mgr->isFolderVisible(1, mode, folder.name)) continue;

            for (auto& part : folder.parts) {
                auto& cfg = mgr->partConfig(1, mode, folder.name, part.name);
                if (!cfg.enabled) continue;
                if (cfg.front != wantFront) continue;

                auto node = AccessoryPartNode::create(part, m_playerIndex == 2);
                if (!node) continue;

                node->setPosition({ cfg.x, cfg.y });
                node->setScale(cfg.scale);
                node->setBaseRotation(cfg.rotation);
                node->setRotation(cfg.rotation);
                node->setLockRotation(cfg.lockRotation);
                addChild(node, z++);
            }
        }
    }

    // Update every part's rotation correction. Each part stores its own Lock Rotation
    // setting, so the decision is made by AccessoryPartNode::applyDynamicRotation.
    void applyPlayerRotation(float extraVisualRotation, float parentRotation) {
        for (CCNode* child : this->getChildrenExt()) {
            auto part = static_cast<AccessoryPartNode*>(child);
            part->applyDynamicRotation(extraVisualRotation, parentRotation);
        }
    }
};
