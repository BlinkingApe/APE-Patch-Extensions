// Stiebler's Silent Running Fix, which depth stress replaces
// (depth-pressure-stress ticket 37).
//
// In silent running below 100 m his fix pulls the ordered depth down little by
// little, in place of water the pumps don't take out. Depth stress lets in real
// water, so with both on the boat sinks twice over. OAE ships the fix on, GWX-KC
// off.
//
// It has one switch in sh3.exe, in Stiebler's own table, which his code compares
// with FF. APE switches it off with depth stress, and on again only if APE was the
// one that switched it off: ape.act keeps that note. APE goes by the code that reads
// the switch, and leaves alone any exe without it.

namespace ApePatcher
{
    public enum SilentFixState
    {
        NotThere,   // no such code, or a switch that is neither on nor off
        Off,
        On,
    }

    public static class SilentRunningFix
    {
        public const string Name = "Silent Running Fix";

        public const int SwitchOffset = 0x14FF03;   // VA 0x0063DF03
        public const int CodeOffset = 0x14A752;     // VA 0x00638752
        public const byte OnByte = 0xFF, OffByte = 0x00;

        // cmp byte ptr [0x63DF03],0xFF; jne
        static readonly byte[] Code = { 0x80, 0x3D, 0x03, 0xDF, 0x63, 0x00, 0xFF, 0x0F, 0x85 };

        public static SilentFixState Classify(byte[] exe)
        {
            if (exe.Length <= SwitchOffset) return SilentFixState.NotThere;
            for (int i = 0; i < Code.Length; i++)
                if (exe[CodeOffset + i] != Code[i]) return SilentFixState.NotThere;
            byte b = exe[SwitchOffset];
            return b == OnByte ? SilentFixState.On : b == OffByte ? SilentFixState.Off : SilentFixState.NotThere;
        }
    }
}
