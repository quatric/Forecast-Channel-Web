// A layout whose top-level panes are all buttons, with slide and fade animations
#include <channel/LayoutButton.h>
#include <cstring>
#include <channel/TextTagProcessor.h>
#include <channel/System.h>

#include <nw4r/lyt/lyt_arcResourceAccessor.h>
#include <nw4r/lyt/lyt_drawInfo.h>
#include <nw4r/lyt/lyt_layout.h>
#include <nw4r/lyt/lyt_pane.h>
#include <nw4r/lyt/lyt_picture.h>
#include <nw4r/math.h>
#include <revolution/GX.h>
#include <revolution/MTX.h>

inline void ButtonGroup::ResetButtons() {
    for (int i = 0; i < mNumButtons; i++) {
        mButtons[i]->Reset();
    }
}

// On a tall screen a layout is drawn 1:1 in the middle. FillScreen makes a full-screen background picture (the blue
// gradient of the settings and question screens) as high as the screen; the rest of the layout stays as authored.
static void StretchBackground(nw4r::lyt::Pane* pane) {
    nw4r::lyt::PaneList& list = pane->GetChildList();
    for (nw4r::lyt::PaneList::Iterator it = list.GetBeginIter(); it != list.GetEndIter(); ++it) {
        nw4r::lyt::Pane* child = &*it;
        nw4r::lyt::Size size = child->GetSize();
        // Only a picture: resizing a container would move the panes anchored inside it.
        if (nw4r::ut::DynamicCast<nw4r::lyt::Picture*>(child) != NULL && size.width >= 600.0f && size.height >= 450.0f) {
            size.height = (f32)gScreenHeight;
            child->SetSize(size);
        } else {
            StretchBackground(child);
        }
    }
}

// The weather pages (today, week, life) are authored for 456 lines. On a tall screen their panes keep their size
// and drawing but are moved apart vertically, so the page fills the space between the belts instead of sitting
// in a small block in the middle.
static void SpreadPage(nw4r::lyt::Pane* root, bool keepSpacing) {
    f32 spread = 0.75f * (f32)gScreenHeight / (f32)SCREEN_HEIGHT;
    nw4r::lyt::PaneList& list = root->GetChildList();
    for (nw4r::lyt::PaneList::Iterator it = list.GetBeginIter(); it != list.GetEndIter(); ++it) {
        nw4r::math::VEC3 t = it->GetTranslate();
        if (strcmp(it->GetName(), "belt_wind") == 0 || strcmp(it->GetName(), "wind_telop") == 0) {
            // the wind belt sits right above the strip with the update time at the bottom of the screen
            t.y = -0.5f * (f32)gScreenHeight + 120.0f;
        } else if (!keepSpacing) {
            t.y *= spread;
        }
        it->SetTranslate(t);
    }
}

void ButtonGroup::FillScreen() {
    if (gScreenHeight != SCREEN_HEIGHT) {
        StretchBackground(mLayout->GetRootPane());
    }
}

ButtonGroup::ButtonGroup(void* arc, const char* layoutName, ButtonColors* colors, bool influencedAlpha)
    : mFadeFrames(0), mFadeFrame(0), mAlpha(255) {
    mResAccessor = new nw4r::lyt::ArcResourceAccessor;
    mResAccessor->Attach(arc, "arc");

    f32 savedBand = -1.0f;
    mLayout = new nw4r::lyt::Layout;
    void* layoutBin = mResAccessor->GetResource(0, layoutName, NULL);
    mLayout->Build(layoutBin, mResAccessor);

    if (gScreenHeight > SCREEN_HEIGHT &&
        (strncmp(layoutName, "day_nWW", 7) == 0 || strncmp(layoutName, "day_nJP", 7) == 0 ||
         strncmp(layoutName, "week_n", 6) == 0 || strncmp(layoutName, "life_nWW", 8) == 0 ||
         strncmp(layoutName, "life_nJP", 8) == 0)) {
        // The today, tomorrow and week pages keep their own spacing (the temperature, its words and the week's columns are
        // made to sit together): only the wind belt moves. The life pages are spread apart.
        SpreadPage(mLayout->GetRootPane(), strncmp(layoutName, "life_", 5) != 0);
        savedBand = gPortraitBand;   // already spread: the buttons must not be moved to the edges as well
        gPortraitBand = 1.0e9f;
    }

    if (gScreenHeight > SCREEN_HEIGHT && strncmp(layoutName, "day_6h_n", 8) == 0) {
        // The hourly page's shadow (bg_filter) is a 608x456 picture. On a tall screen it is stretched, up and down from the
        // middle, to the inner edges of the two button bars (62 lines high each, at the edges of the screen), so it
        // shades the belts and the whole page behind the hours and leaves the bars alone.
        nw4r::lyt::Pane* filter = mLayout->GetRootPane()->FindPaneByName("bg_filter", true);
        if (filter != NULL) {
            nw4r::lyt::Size size = filter->GetSize();
            f32 height = (f32)gScreenHeight - 2.0f * 62.0f;
            size.height = height > (f32)SCREEN_HEIGHT ? height : (f32)SCREEN_HEIGHT;
            filter->SetSize(size);
        }
    }

    mDrawInfo = new nw4r::lyt::DrawInfo;
    mDrawInfo->SetInfluencedAlpha(influencedAlpha);
    mDrawInfo->SetLocationAdjust(true);

    f32 aspect = gWidescreen ? 832.0f / 608.0f : 1.0f;
    f32 sx = 1.0f / aspect;
    mDrawInfo->SetLocationAdjustScale(nw4r::math::VEC2(sx, 1.0f));
    mDrawInfo->SetViewRect(mLayout->GetLayoutRect());

    nw4r::math::MTX34 mtx;
    PSMTXIdentity(mtx);
    mDrawInfo->SetViewMtx(mtx);

    mTagProcessor = new TextTagProcessor;

    nw4r::lyt::PaneList& panes = mLayout->GetRootPane()->GetChildList();
    mNumButtons = 0;
    for (nw4r::lyt::PaneList::Iterator it = panes.GetBeginIter(); it != panes.GetEndIter(); ++it) {
        if (mNumButtons >= BUTTON_GROUP_MAX_BUTTONS) {
            break;
        }

        mButtons[mNumButtons++] = new LayoutButton(&*it, mDrawInfo, colors, mTagProcessor);
    }

    if (savedBand >= 0.0f) {
        gPortraitBand = savedBand;
    }

    ResetButtons();

    mSlidingOut = FALSE;
    mSlideFrames = 15;
    mSlideFrame = 0;
}

ButtonGroup::~ButtonGroup() {
    for (int i = 0; i < mNumButtons; i++) {
        delete mButtons[i];
    }

    delete mTagProcessor;
    delete mDrawInfo;
    delete mLayout;
    mResAccessor->Detach();
    delete mResAccessor;
}

void ButtonGroup::Reset() {
    for (int i = 0; i < mNumButtons; i++) {
        mButtons[i]->Reset();
    }

    mSlidingOut = FALSE;
    mSlideFrames = 15;
    mSlideFrame = 0;
}

void ButtonGroup::ReleaseAll() {
    for (int i = 0; i < mNumButtons; i++) {
        mButtons[i]->Release();
    }

    mSlidingOut = FALSE;
    mSlideFrames = 15;
    mSlideFrame = 0;
}

inline void ButtonGroup::UpdateAll() {
    for (int i = 0; i < mNumButtons; i++) {
        mButtons[i]->Update();
    }
}

inline void ButtonGroup::ApplySlide(f32 offset) {
    for (int i = 0; i < mNumButtons; i++) {
        mButtons[i]->mSlideOffset = offset * (mButtons[i]->mPane->GetTranslate().y > 0.0f ? 1 : -1);
    }
}

inline void ButtonGroup::ApplyAlpha(s32 alpha) {
    for (int i = 0; i < mNumButtons; i++) {
        mButtons[i]->SetAlpha(alpha);
    }
}

void ButtonGroup::Calc() {
    for (int i = 0; i < mNumButtons; i++) {
        mButtons[i]->Calc();
    }

    if (mSlidingOut) {
        if (mSlideFrame < mSlideFrames) {
            mSlideFrame++;
        }
    } else if (mSlideFrame > 0) {
        mSlideFrame--;
    }

    f32 height;
    if (mNumButtons > 0) {
        height = nw4r::math::FAbs(mButtons[0]->mRect.top - mButtons[0]->mRect.bottom);
    } else {
        height = 0.0f;
    }

    // The Wii's PowerPC divide returns 0 for a zero divisor; x86 traps, and the
    // fade length is still 0 until the screen calls FadeIn().
    f32 offset = mSlideFrames != 0 ? height * mSlideFrame / mSlideFrames : 0.0f;
    ApplySlide(offset);

    if (mFadingOut) {
        if (mFadeFrame < mFadeFrames) {
            mFadeFrame++;
        }
    } else if (mFadeFrame > 0) {
        mFadeFrame--;
    }

    s32 alpha = mFadeFrames != 0 ? 255 - mFadeFrame * 255 / mFadeFrames : 255;
    mAlpha = alpha;
    ApplyAlpha(alpha);
}

void ButtonGroup::Draw() {
    f32 near = 0.0f;
    f32 far = 1.0f;
    if ((s32)mLayout->GetOriginType() == nw4r::lyt::ORIGINTYPE_CENTER) {
        near = -near;
        far = -far;
    }

    nw4r::ut::Rect rect = mLayout->GetLayoutRect();
    Mtx44 proj;
    C_MTXOrtho(proj, StretchLayoutEdgeY(rect.top), StretchLayoutEdgeY(rect.bottom), rect.left, rect.right, near, far);
    GXSetProjection(proj, GX_ORTHOGRAPHIC);
    GXSetNumChans(1);
    GXSetCullMode(GX_CULL_NONE);
    GXSetZMode(GX_FALSE, GX_NEVER, GX_FALSE);

    UpdateAll();

    mLayout->CalculateMtx(*mDrawInfo);

    for (int j = 0; j < mNumButtons; j++) {
        mButtons[j]->Draw();
    }
}

LayoutButton* ButtonGroup::HitTest(f32 x, f32 y) {
    if (mFadingOut && mFadeFrame >= mFadeFrames) {
        return NULL;
    }

    Vec pos;
    pos.x = x;
    pos.y = y;
    pos.z = 0.0f;

    Mtx inv;
    PSMTXInverse(mDrawInfo->GetViewMtx(), inv);
    PSMTXMultVec(inv, &pos, &pos);

    for (int i = mNumButtons - 1; i >= 0; i--) {
        if (mButtons[i]->Contains(pos.x, pos.y)) {
            return mButtons[i];
        }
    }

    return NULL;
}

LayoutButton* ButtonGroup::FindButton(const char* name) {
    s32 count = mNumButtons;
    for (int i = 0; i < count; i++) {
        if (mButtons[i]->IsName(name)) {
            return mButtons[i];
        }
    }

    return NULL;
}

void ButtonGroup::SlideIn(s32 frames) {
    mSlidingOut = FALSE;
    if (frames != mSlideFrames) {
        mSlideFrame = mSlideFrames != 0 ? mSlideFrame * frames / mSlideFrames : 0;
        mSlideFrames = frames;
    }
}

void ButtonGroup::SlideOut(s32 frames) {
    mSlidingOut = TRUE;
    if (frames != mSlideFrames) {
        mSlideFrame = mSlideFrames != 0 ? mSlideFrame * frames / mSlideFrames : 0;
        mSlideFrames = frames;
    }
}

void ButtonGroup::FadeIn(s32 frames) {
    mFadingOut = FALSE;
    if (frames != mFadeFrames) {
        mFadeFrame = mFadeFrames != 0 ? mFadeFrame * frames / mFadeFrames : 0;
        mFadeFrames = frames;
    }
}

void ButtonGroup::SetButtonParams(s32 brightness, s32 highlightFrame, s32 highlightFrames) {
    for (int i = 0; i < mNumButtons; i++) {
        mButtons[i]->SetParams(brightness, highlightFrame, highlightFrames);
    }
}

void ButtonGroup::SetPaneAlpha(s32 alpha) {
    for (int i = 0; i < mNumButtons; i++) {
        mButtons[i]->SetPaneAlpha(alpha);
    }
}

void ButtonGroup::SetViewMtx(const nw4r::math::MTX34& mtx) {
    mDrawInfo->SetViewMtx(mtx);
}

void ButtonGroup::SetSlideOffset(f32 offset) {
    LayoutButton* b;
    for (int i = 0; i < mNumButtons; i++) {
        b = mButtons[i];
        b->SetSlideOffset(offset);
    }
}
