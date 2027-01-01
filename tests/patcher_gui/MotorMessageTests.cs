// The flooding warning's text, and Stiebler's Silent Running Fix, which goes off with
// depth stress (depth-pressure-stress ticket 37).

using System;
using System.IO;
using System.Text;
using ApePatcher;

namespace ApePatcher.Tests
{
    static class MotorMessageTests
    {
        const string German = "Wasser im E-Maschinenraum! Lenzen oder Motoren stopp, für alle Fälle!";
        static readonly string Longest = new string('\u00e4', 120);

        static void On(int codePage, Action test)
        {
            Encoding before = DieselReport.GameText;
            DieselReport.GameText = Encoding.GetEncoding(codePage);
            try { test(); }
            finally { DieselReport.GameText = before; }
        }

        static PatchState Depth(PatchSession s, bool on)
        {
            PatchState d = s.Current.Clone();
            d.DepthApplied = on;
            return d;
        }

        static void Apply(Fixtures.Install fx, Action<PatchState> change)
        {
            PatchSession s = fx.Session();
            PatchState d = s.Current.Clone();
            change(d);
            WriteReport r = s.Apply(d);
            Check.True(r.Ok, r.Message);
            PatchSession after = fx.Session();
            Check.True(after.Plan(after.Current.Clone()).Empty, "nothing is left to apply");
        }

        static string ReviewText(PatchSession s, PatchState d)
        {
            StringBuilder sb = new StringBuilder();
            foreach (ReviewGroup g in Review.Build(s.Install, s.Plan(d), d).Groups)
                foreach (ReviewLine l in g.Lines) sb.AppendLine(l.Text);
            return sb.ToString();
        }

        /// <summary>The warning as ape.act holds it, byte for byte.</summary>
        static byte[] InFile(Fixtures.Install fx)
        {
            byte[] image = File.ReadAllBytes(Path.Combine(fx.Dir, "ape.act"));
            ApeActStruct s = fx.Manifest.DepthExtrasStruct;
            int at = s.Offset + s.FieldAt("warning"), n = 0;
            while (image[at + n] != 0) n++;
            return Fixtures.Slice(image, at, n);
        }

        // -- the message -------------------------------------------------------

        public static void Test_TheTemplateHoldsApesOwnWarningAndTheWindowOpensWithIt()
        {
            Check.Equal(DepthStress.DefaultMessage, Fixtures.Stock(true).Session().Current.MotorMessage, "default");
        }

        public static void Test_APlayersWarningIsWrittenInTheGamesAlphabetAndReadsBack()
        {
            foreach (string text in new string[] { German, Longest })
                On(1252, delegate
                {
                    Fixtures.Install fx = Fixtures.Stock(true);
                    Apply(fx, delegate(PatchState d) { d.DepthApplied = true; d.MotorMessage = "  " + text + " "; });
                    Check.Equal(text, Encoding.GetEncoding(1252).GetString(InFile(fx)), "in ape.act");
                    Check.Equal(text, fx.Session().Current.MotorMessage, "read back");
                });
        }

        public static void Test_TheLongestTextOfTwoByteCharactersFits()
        {
            On(932, delegate
            {
                Fixtures.Install fx = Fixtures.Stock(true);
                string text = new string('\u6c34', 120);
                Apply(fx, delegate(PatchState d) { d.DepthApplied = true; d.MotorMessage = text; });
                Check.Equal(240, InFile(fx).Length, "two bytes each");
                Check.Equal(text, fx.Session().Current.MotorMessage, "read back");
            });
        }

        public static void Test_AShorterTextLeavesNothingOfALongerOneAndEmptyMeansApesOwn()
        {
            On(1252, delegate
            {
                Fixtures.Install fx = Fixtures.Stock(true);
                Apply(fx, delegate(PatchState d) { d.DepthApplied = true; d.MotorMessage = Longest; });
                Apply(fx, delegate(PatchState d) { d.MotorMessage = "Wasser!"; });
                Check.Equal("Wasser!", fx.Session().Current.MotorMessage, "shorter");
                Apply(fx, delegate(PatchState d) { d.MotorMessage = " "; });
                Check.Equal(DepthStress.DefaultMessage, fx.Session().Current.MotorMessage, "empty");
            });
        }

        public static void Test_AnUntouchedWarningStaysByteForByteUnderAnotherAlphabet()
        {
            Fixtures.Install fx = Fixtures.Stock(true);
            On(1252, delegate { Apply(fx, delegate(PatchState d) { d.DepthApplied = true; d.MotorMessage = German; }); });
            byte[] before = InFile(fx);
            On(932, delegate { Apply(fx, delegate(PatchState d) { d.Tier2Depth = 210; }); });
            Check.Equal(Hex.ToString(before), Hex.ToString(InFile(fx)), "same bytes");
        }

        public static void Test_AWarningTheGameCantShowIsRefusedUnlessThereIsNoWarning()
        {
            On(1252, delegate
            {
                foreach (string bad in new string[] { "20 %", "a|b", new string('x', 121), "\u6c34" })
                {
                    Fixtures.Install fx = Fixtures.Stock(true);
                    PatchSession s = fx.Session();
                    PatchState d = Depth(s, true);
                    d.MotorMessage = bad;
                    Check.True(d.MotorMessageProblem != null, bad);
                    Check.False(s.Apply(d).Ok, "refused: " + bad);
                    Check.False(File.Exists(Path.Combine(fx.Dir, "ape.act")), "nothing written");

                    d.MotorDamage = 0;
                    WriteReport r = s.Apply(d);
                    Check.True(r.Ok, r.Message);
                    Check.Equal(DepthStress.DefaultMessage, fx.Session().Current.MotorMessage, "the bad text isn't kept");
                }
            });
        }

        public static void Test_TheReviewQuotesTheWarningAndItsLevel()
        {
            PatchSession s = Fixtures.Stock(true).Session();
            PatchState d = Depth(s, true);
            Check.Contains("At 15.0% the chief engineer warns you once: \u201c" + DepthStress.DefaultMessage, ReviewText(s, d), "default");
            d.MotorMessage = "Wasser!";
            Check.Contains("\u201cWasser!\u201d", ReviewText(s, d), "own");
            d.MotorDamage = 0;
            Check.False(ReviewText(s, d).Contains("warns you"), "none without motor damage");
        }

        public static void Test_V116sApeActReadsBackWithApesOwnWarning()
        {
            Fixtures.Install fx = Fixtures.Stock(true);
            File.Copy(Path.Combine(Fixtures.RepoRoot(), @"tests\patcher_gui\fixtures\ape-v1.16.act"), Path.Combine(fx.Dir, "ape.act"));
            PatchSession s = fx.Session();
            Check.Equal(DepthStress.DefaultMessage, s.Current.MotorMessage, "default");
            Check.False(s.Current.SilentFixByApe, "and no note");
        }

        // -- Stiebler's Silent Running Fix --------------------------------------

        static Fixtures.Install WithFix(byte value)
        {
            Fixtures.Install fx = Fixtures.Stock(true);
            byte[] exe = fx.ExeBytes();
            Hex.ToBytes("803d03df6300ff0f85").CopyTo(exe, 0x14A752);
            exe[0x14FF03] = value;
            File.WriteAllBytes(fx.Sh3Exe, exe);
            return fx;
        }

        static byte Switch(Fixtures.Install fx) { return fx.ExeBytes()[0x14FF03]; }

        static void SetSwitch(Fixtures.Install fx, byte value)
        {
            byte[] exe = fx.ExeBytes();
            exe[0x14FF03] = value;
            File.WriteAllBytes(fx.Sh3Exe, exe);
        }

        public static void Test_TheFixGoesOffWithDepthStressAndComesBackWithoutIt()
        {
            Fixtures.Install fx = WithFix(0xFF);
            byte[] before = fx.ExeBytes();
            PatchSession s = fx.Session();
            Check.Contains("Silent Running Fix is switched off", ReviewText(s, Depth(s, true)), "the review says so");
            Apply(fx, delegate(PatchState d) { d.DepthApplied = true; });
            Check.Equal((byte)0, Switch(fx), "off");

            s = fx.Session();
            Check.Contains("is switched on again", ReviewText(s, Depth(s, false)), "and that it comes back");
            Apply(fx, delegate(PatchState d) { d.DepthApplied = false; });
            Check.Equal(Hex.ToString(before), Hex.ToString(fx.ExeBytes()), "sh3.exe as it was");
        }

        public static void Test_AFixThePlayerHadOffStaysOff()
        {
            Fixtures.Install fx = WithFix(0);
            Apply(fx, delegate(PatchState d) { d.DepthApplied = true; });
            Apply(fx, delegate(PatchState d) { d.DepthApplied = false; });
            Check.Equal((byte)0, Switch(fx), "still off");
        }

        public static void Test_TheNoteOutlivesOtherChangesAndOtherFeatures()
        {
            Fixtures.Install fx = WithFix(0xFF);
            Apply(fx, delegate(PatchState d) { d.DepthApplied = true; });
            Apply(fx, delegate(PatchState d) { d.Tier2Depth = 200; d.TorpedoFaultsApplied = true; });
            Apply(fx, delegate(PatchState d) { d.DepthApplied = false; });
            Check.Equal((byte)0xFF, Switch(fx), "on again, with torpedo faults still there");
            SetSwitch(fx, 0);   // now the player's own choice
            Apply(fx, delegate(PatchState d) { d.TorpedoFaultsApplied = false; });
            Check.Equal((byte)0, Switch(fx), "no longer APE's to switch on");
        }

        public static void Test_SwitchedOnAgainByThePlayerItGoesOffAtTheNextApply()
        {
            Fixtures.Install fx = WithFix(0xFF);
            Apply(fx, delegate(PatchState d) { d.DepthApplied = true; });
            SetSwitch(fx, 0xFF);
            PatchSession s = fx.Session();
            Check.True(s.Plan(s.Current.Clone()).Touches(DepthStress.PatchId), "a change is waiting");
            Apply(fx, delegate(PatchState d) { });
            Check.Equal((byte)0, Switch(fx), "off again");
            SetSwitch(fx, 0xFF);
            Apply(fx, delegate(PatchState d) { d.DepthApplied = false; });
            Check.Equal((byte)0xFF, Switch(fx), "taking depth stress out leaves it on");
        }

        public static void Test_AnUnknownSwitchOrExeIsLeftAloneAndDepthStressStillApplies()
        {
            Fixtures.Install odd = WithFix(0x7F);
            Apply(odd, delegate(PatchState d) { d.DepthApplied = true; });
            Check.Equal((byte)0x7F, Switch(odd), "neither on nor off");

            Fixtures.Install other = WithFix(0xFF);
            byte[] exe = other.ExeBytes();
            exe[0x14A752] ^= 1;
            File.WriteAllBytes(other.Sh3Exe, exe);
            Apply(other, delegate(PatchState d) { d.DepthApplied = true; });
            Check.Equal((byte)0xFF, Switch(other), "not Stiebler's code");
        }

        public static void Test_OtherFeaturesLeaveTheFixOn()
        {
            Fixtures.Install fx = WithFix(0xFF);
            Apply(fx, delegate(PatchState d) { d.TorpedoFaultsApplied = true; d.HydrophonesApplied = true; });
            Check.Equal((byte)0xFF, Switch(fx), "on");
        }

        public static void Test_AFailedApplyLeavesTheFixOn()
        {
            Fixtures.Install fx = WithFix(0xFF);
            byte[] before = fx.ExeBytes();
            PatchSession s = fx.Session();
            s.WriteApeActBytes = delegate { throw new IOException("disk full"); };
            Check.False(s.Apply(Depth(s, true)).Ok, "the apply fails");
            Check.Equal(Hex.ToString(before), Hex.ToString(fx.ExeBytes()), "sh3.exe is put back");
        }
    }
}
