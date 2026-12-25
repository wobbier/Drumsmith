#pragma once
#include "CoreGame/BandRoster.h"
#include "Venue/Performer.h"
#include "Venue/VenueKit.h"
#include <array>

// One temporary set and one lens, far below the live show. Expose a print at a
// time, then keep only the small render textures until the montage is cleared.
class FinaleAlbum
{
public:
    static constexpr int Count = 7;
    static std::string PrintPath( int inIndex );
    struct Signature
    {
        std::string Name;
        bool Paw;
    };
    static std::vector<Signature> Signatures( const std::vector<BandRoster::Member>& inBand );
    const std::vector<Signature>& Autographs() const { return m_autographs; }

    void Begin( World& inWorld, std::vector<BandRoster::Member> inBand );
    void Develop();
    bool Ready() const { return m_print == Count; }
    void Clear();

private:
    void Arrange();
    void Strike();

    VenueKit m_cast, m_scenery;
    std::vector<BandRoster::Member> m_band;
    std::vector<Signature> m_autographs;
    std::vector<Performer> m_people;
    EntityHandle m_camera;
    std::array<SharedPtr<Moonlight::Texture>, Count> m_prints;
    int m_print = -1;
    int m_wait = 0;
    uint32_t m_exposure = 0;
};
