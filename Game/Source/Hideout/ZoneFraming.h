#pragma once
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>
#include <vector>

// The view of a part of the hideout for a category of the front-end menu (UI/FrontEndMenu.h),
// worked out from what the category's tags are on when the room has no HideoutZone marker for it
// (Docs/Hideout-and-Progression.md → The front-end menu over the room). Plain data in, plain data
// out: no engine, no scene, so the tests can hold it to its rules.
//
// The eye stays where the overview's is, so the move reads as a head turn rather than a flight;
// the camera turns to the points and picks the field of view that puts every one of them inside
// the free part of the screen, where the tags may go (right of the menu's list and the header,
// above the radio). Room space is the engine's: y up, left-handed (looking along +x, right is -z).

struct ZonePose
{
    glm::vec3 Eye{ 0.f };
    glm::vec3 Target{ 0.f, 0.f, 1.f };
    float FieldOfView = 55.f;   // vertical, degrees
};

// Where the tags' middles may go, as fractions of the screen (x from the left, y from the top).
struct ZoneScreen
{
    float Aspect = 16.f / 9.f;
    float Left = 0.45f;
    float Right = 0.92f;
    float Top = 0.14f;
    float Bottom = 0.76f;
    // The field of view never goes narrower or wider than these (vertical, degrees).
    float MinFieldOfView = 24.f;
    float MaxFieldOfView = 80.f;
};

// A view from inOverview's eye that puts every point in front of it inside inScreen's free part.
// Points behind the overview's eye are left out. False, with outPose the overview, when none is
// left. When the widest field of view can't fit them all, the widest is used.
bool FrameZone( const ZonePose& inOverview, const std::vector<glm::vec3>& inPoints, const ZoneScreen& inScreen, ZonePose& outPose );

// Where a point lands on the screen through a pose (fractions, x from the left, y from the top);
// false when it is behind the eye.
bool ZoneProject( const ZonePose& inPose, float inAspect, const glm::vec3& inPoint, glm::vec2& outScreen );
