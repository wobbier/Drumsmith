#pragma once
#include "Config/PlayerProfile.h"
#include <cstddef>
#include <string>
#include <vector>

struct ProgressionCandidate;
class Progression;

// The band as the player has made it (Docs/Hideout-and-Progression.md → The band's looks): the
// player at the drums (PlayerProfile::PlayerLook over the drummer the game starts them as), and who
// sits in each other seat (PlayerProfile::BandMembers), dressed and named as the player changed
// them (PlayerProfile::MemberLooks) over the candidate's own look (Story.json). Everything that
// builds or names a member asks here: the hideout's drummer and members, the band on stage, the
// band panel.
namespace BandRoster
{
    // The player's own seat: always filled, by nobody's audition.
    inline constexpr const char* kPlayerSeat = "drums";
    // The seats the auditions fill, in the order the roster lists them (after the player).
    const std::vector<std::string>& Seats();
    // The seat's member on stage (VenueData::Drums, Bass, Guitar, Vocals, Keys); -1 for no such seat.
    int StageMember( const std::string& inSeat );
    // Who plays it, in words: "drummer", "bassist", "guitarist", "singer", "keys player".
    std::string SeatPlayer( const std::string& inSeat );

    // Town bodies and skins keep their generated indices. The fox and its palettes follow them.
    int BodyCount();
    int SkinCount();
    // The picker numbers skins within this range. Profile and stage lookups use global indices.
    struct SkinRange
    {
        int First;
        int Count;
    };
    SkinRange SkinsFor( int inBody );
    // A body's People model name ("BodyType1_Mother_02"), and its place in the cast (-1 for a name
    // that isn't in it: a body since removed, or a typo).
    std::string BodyName( int inBody );
    int BodyIndex( const std::string& inName );
    // The same for skins ("PolygonTown_03_B").
    std::string SkinName( int inSkin );
    int SkinIndex( const std::string& inName );
    // What the Performer loads: the body's model and the skin's texture (empty for one out of range).
    std::string BodyModel( int inBody );
    std::string SkinTexture( int inSkin );
    // Whether the UV layout of the body matches the skin. False for an invalid index.
    bool BodyWears( int inBody, int inSkin );

    // A member as the game shows them: the player (Seat kPlayerSeat, no Candidate) or a hired one.
    struct Member
    {
        std::string Seat;
        const ProgressionCandidate* Candidate = nullptr;    // null for the player
        std::string Name;
        int Body = 0;           // BodyIndex
        int Skin = 0;           // SkinIndex
        std::vector<std::string> Attachments;
        SkinColors Colors;
    };

    // The member in inSeat: the candidate the player took there, in their saved look. A saved body
    // or skin that is no longer in the cast falls back to the candidate's own, and one of those
    // that isn't either to the cast's plain body (BodyType1_Rigged) and its first skin. False for
    // an empty seat, or one whose candidate the story no longer has. kPlayerSeat is always the
    // player (Player).
    bool Find( const std::string& inSeat, const Progression& inProgression, const PlayerProfile& inProfile, Member& outMember );
    // The player first, then every filled seat's member in Seats order.
    std::vector<Member> Members( const Progression& inProgression, const PlayerProfile& inProfile );
    // The player's own drummer, in their saved look (PlayerProfile::PlayerLook), with the same
    // fallbacks to how they start (PlayerAsTheyCame).
    Member Player( const PlayerProfile& inProfile );
    // The candidate as they came to the audition, in inSeat.
    Member AsTheyCame( const std::string& inSeat, const ProgressionCandidate& inCandidate );
    // The player as the game starts them: kPlayerName, the drummer the hideout always showed
    // (BodyType1_Son_01 in PolygonTown_01_A).
    Member PlayerAsTheyCame();
    inline constexpr const char* kPlayerName = "You";
    // The member as they came: PlayerAsTheyCame for the player, AsTheyCame for a hired member.
    Member Default( const Member& inMember );
    // Whether the member differs from how they came.
    bool Changed( const Member& inMember );

    // The longest name kept, in bytes (a cut never splits a UTF-8 character).
    constexpr size_t kMaxName = 24;
    // inName as a member's name: spaces trimmed, control characters dropped, cut to kMaxName.
    std::string CleanName( const std::string& inName );
    // Writes inMember's name, body, skin and attachments to its candidate's MemberLooks entry (the
    // player's to PlayerLook), keeping only what differs from how they came (one that differs in
    // nothing is removed). The name is cleaned; an empty one is the default. A body or skin out of
    // range is the default. False for a hired member with no candidate. Doesn't save the profile.
    bool Keep( const Member& inMember, PlayerProfile& ioProfile );
}
