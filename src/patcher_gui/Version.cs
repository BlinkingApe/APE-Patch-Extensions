// APE's own release version -- not the game's, not h.sie's.
//
// A bare two-part number is enough: it only has to answer "which release."
// "Which exact build" is already answered by the Sha256 the header shows next
// to it (ticket 03).

namespace ApePatcher
{
    public static class ApeVersion
    {
        public const string Current = "1.18";

        // What the window shows. build.cmd test marks a build that is not a release.
#if TEST_BUILD
        public const string Shown = Current + " TEST BUILD";
#else
        public const string Shown = Current;
#endif
    }
}
