// "No contact prompt" (.scratch/no-contact-prompt): one sh3.exe site that makes the
// sighting handler leave before it asks. Through PatchSession only.

using System;
using System.IO;
using ApePatcher;

namespace ApePatcher.Tests
{
    static class ContactPromptTests
    {
        const int Va = 0x47DC46, Offset = 0x7DC46;   // .text sits at its RVA in the file

        static PatchState Want(PatchSession session, bool on)
        {
            PatchState s = session.Current.Clone();
            s.NoContactPromptApplied = on;
            return s;
        }

        public static void Test_AStockInstallOpensUnticked()
        {
            PatchSession session = Fixtures.Stock(true).Session();
            Check.True(session.Install.Available(Manifest.ContactPromptPatchId), "offered");
            Check.False(session.Current.NoContactPromptApplied, "and off");
        }

        public static void Test_ApplyingJumpsToTheHandlersOwnExitAndChangesNothingElse()
        {
            Fixtures.Install fx = Fixtures.Stock(true);
            byte[] before = fx.ExeBytes();
            PatchSession session = fx.Session();
            WriteReport report = session.Apply(Want(session, true));
            Check.True(report.Ok, report.Message);

            byte[] after = fx.ExeBytes();
            Check.True(after[Offset] == 0xEB, "a short jump");
            Check.Equal(0x47DC1B, Va + 2 + (sbyte)after[Offset + 1], "to the exit that shows nothing");
            for (int i = 0; i < before.Length; i++)
                if (before[i] != after[i] && (i < Offset || i >= Offset + 5))
                    throw new Exception("byte 0x" + i.ToString("X") + " changed too");

            PatchSession reopened = fx.Session();
            Check.True(reopened.Current.NoContactPromptApplied, "the box reopens ticked");
            Check.False(reopened.Current.HullApplied, "hull repair is not dragged along");
            Check.False(reopened.Current.DieselApplied, "nor diesel damage");
        }

        public static void Test_UntickingRestoresTheExeExactly()
        {
            Fixtures.Install fx = Fixtures.Stock(true);
            byte[] before = fx.ExeBytes();
            PatchSession session = fx.Session();
            Check.True(session.Apply(Want(session, true)).Ok, "on");
            session = fx.Session();
            Check.True(session.Apply(Want(session, false)).Ok, "off");
            Check.Bytes(before, fx.ExeBytes(), "sh3.exe is the original again");
        }

        public static void Test_ItDoesNotNeedDieselDamagesSwitch()
        {
            Fixtures.Install fx = Fixtures.Stock(false);
            PatchSession session = fx.Session();
            Check.True(session.Apply(Want(session, true)).Ok, "h.sie's flag 20 is off, and this still applies");
            Check.True(fx.Session().Current.NoContactPromptApplied, "and holds");
        }

        public static void Test_OtherCodeAtTheExitIsRefused()
        {
            Fixtures.Install fx = Fixtures.Stock(true);
            byte[] exe = fx.ExeBytes();
            exe[0x7DC1B] ^= 0xFF;     // where the jump would land
            File.WriteAllBytes(fx.Sh3Exe, exe);
            PatchSession session = fx.Session();
            Check.False(session.Apply(Want(session, true)).Ok, "refused");
            Check.Bytes(exe, fx.ExeBytes(), "and nothing written");
        }

        public static void Test_TheReviewSaysWhatHappens()
        {
            Fixtures.Install fx = Fixtures.Stock(true);
            PatchSession session = fx.Session();
            PatchState want = Want(session, true);
            WritePlan plan = session.Plan(want);
            Check.True(plan.Touches(Manifest.ContactPromptPatchId), "planned");
            Review r = Review.Build(session.Install, plan, want);
            Check.Equal(1, r.Groups.Count, "one feature");
            Check.Equal("No contact prompt", r.Groups[0].Title, "by its name in the window");
        }
    }
}
