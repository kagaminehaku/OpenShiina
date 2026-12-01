// C# Game/SchemeDetector.cs: the schemes that open a game's archives, for a game whose .exe is not
// in GameMap (renamed, or a version GARbro-Mod does not list): every scheme with keys is tried on a
// few files of each archive whose first bytes are known once decoded (S25 pictures "S25\0", Ogg
// "OggS", RIFF WAVE). The index of an archive does not depend on a game's whole key (its
// ShiinaImage), so an archive that opens proves little: the files must come out right. Schemes
// that differ only in what those first bytes do not reach (the DecodeBin's date, for one) all
// pass: the player then asks.
#pragma once

#include <string>
#include <vector>

namespace openshiina::game {

class SchemeDetector
{
public:
    /// A scheme that decoded the files tried: its name, and how many came out right of how many.
    struct Candidate
    {
        std::string Name;
        int Right = 0, Tried = 0;
    };

    /// The schemes that decode every file tried in folder, best first (empty when none does, or the
    /// folder has no archives of keyed WARC versions). The schemes are FormatManager's.
    static std::vector<Candidate> Detect(const std::string& folder);
};

} // namespace openshiina::game
