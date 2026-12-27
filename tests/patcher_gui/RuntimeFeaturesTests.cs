// The two runtime features sharing one ape.act (ADR-0006): depth stress and
// torpedo faults each have an on/off flag there. ape.act is deployed while either
// is on and deleted when neither is, and switching one leaves the other alone.
//
// Like the other session tests, these go through PatchSession only.

using System;
using System.IO;
using ApePatcher;

namespace ApePatcher.Tests
{
    static class RuntimeFeaturesTests
    {
        static string ApeActOf(Fixtures.Install fx) { return Path.Combine(fx.Dir, "ape.act"); }

        static PatchState Want(PatchSession session, bool depth, bool torpedo)
        {
            PatchState s = session.Current.Clone();
            s.DepthApplied = depth;
            s.TorpedoFaultsApplied = torpedo;
            return s;
        }

        static void Apply(Fixtures.Install fx, bool depth, bool torpedo)
        {
            PatchSession session = fx.Session();
            WriteReport report = session.Apply(Want(session, depth, torpedo));
            Check.True(report.Ok, report.Message);
        }

        /// <summary>What an install's files and a reopened session say about both
        /// features.</summary>
        static void Holds(Fixtures.Install fx, bool depth, bool torpedo, string what)
        {
            Check.Equal(depth || torpedo, File.Exists(ApeActOf(fx)), what + ": ape.act there");
            if (depth || torpedo)
            {
                byte[] image = File.ReadAllBytes(ApeActOf(fx));
                ApeActStruct s = fx.Manifest.FeatureFlagsStruct;
                Check.Equal(depth ? 1u : 0u, BitConverter.ToUInt32(image, s.Offset + s.FieldAt("depth_stress")),
                    what + ": the depth stress flag");
                Check.Equal(torpedo ? 1u : 0u, BitConverter.ToUInt32(image, s.Offset + s.FieldAt("torpedo_faults")),
                    what + ": the torpedo faults flag");
            }
            PatchSession after = fx.Session();
            Check.Equal(depth, after.Install.Applied(DepthStress.PatchId), what + ": depth stress applied");
            Check.Equal(torpedo, after.Install.Applied(TorpedoFaults.PatchId), what + ": torpedo faults applied");
            Check.Equal(depth, after.Current.DepthApplied, what + ": depth stress reads back");
            Check.Equal(torpedo, after.Current.TorpedoFaultsApplied, what + ": torpedo faults read back");
            Check.True(after.Plan(after.Current.Clone()).Empty, what + ": and nothing is left to apply");
        }

        // -- deploying and deleting --------------------------------------------

        public static void Test_TorpedoFaultsAreOffInAFreshStateAndAStockInstall()
        {
            Check.False(new PatchState().TorpedoFaultsApplied, "off by default");
            Holds(Fixtures.Stock(true), false, false, "a stock install");
        }

        public static void Test_EveryCombinationIsReachedFromEveryOther()
        {
            for (int from = 0; from < 4; from++)
                for (int to = 0; to < 4; to++)
                {
                    if (from == to) continue;
                    Fixtures.Install fx = Fixtures.Stock(true);
                    Apply(fx, (from & 1) != 0, (from & 2) != 0);
                    Apply(fx, (to & 1) != 0, (to & 2) != 0);
                    Holds(fx, (to & 1) != 0, (to & 2) != 0, "state " + Fmt.Int(from) + " to " + Fmt.Int(to));
                }
        }

        public static void Test_SwitchingTorpedoFaultsLeavesTheDepthValuesAlone()
        {
            Fixtures.Install fx = Fixtures.Stock(true);
            PatchSession session = fx.Session();
            PatchState want = Want(session, true, false);
            want.Tier2Depth = 180;
            want.HullMult2 = 3.5;
            Check.True(session.Apply(want).Ok, "depth stress alone");
            byte[] alone = File.ReadAllBytes(ApeActOf(fx));

            Apply(fx, true, true);
            byte[] both = File.ReadAllBytes(ApeActOf(fx));
            ApeActStruct s = fx.Manifest.FeatureFlagsStruct;
            int differing = 0;
            for (int i = 0; i < both.Length; i++)
                if (both[i] != alone[i] && (i < s.Offset + s.FieldsStart || i >= s.Offset + s.Size)) differing++;
            Check.Equal(0, differing, "only the flags change");

            Apply(fx, true, false);
            Check.Bytes(alone, File.ReadAllBytes(ApeActOf(fx)), "and switching it off undoes just that");
        }

        public static void Test_EachChangeIsCountedForTheFeatureItIsAbout()
        {
            Fixtures.Install fx = Fixtures.Stock(true);
            Apply(fx, true, false);

            PatchSession session = fx.Session();
            WritePlan plan = session.Plan(Want(session, true, true));
            Check.True(plan.Touches(TorpedoFaults.PatchId), "torpedo faults change");
            Check.False(plan.Touches(DepthStress.PatchId), "depth stress doesn't");
            Check.Equal(1, plan.FeatureCount, "one feature");
            WriteReport on = session.Apply(Want(session, true, true));
            Check.Equal("Written: Torpedo faults (ape.act deployed).", on.Message, "and one is named");

            PatchSession second = fx.Session();
            WriteReport off = second.Apply(Want(second, false, true));
            Check.Equal("Written: Depth stress (switched off in ape.act).", off.Message, "the file stays");

            PatchSession third = fx.Session();
            WriteReport gone = third.Apply(Want(third, false, false));
            Check.Equal("Written: Torpedo faults (ape.act removed).", gone.Message, "the last one takes it out");
        }

        public static void Test_AWrongFlagsMarkerInTheTemplateRefusesEitherFeature()
        {
            foreach (bool depth in new bool[] { true, false })
            {
                Fixtures.Install fx = Fixtures.Stock(true);
                byte[] template = (byte[])fx.ApeActTemplate().Clone();
                template[fx.Manifest.FeatureFlagsStruct.Offset + 3] ^= 0x20;
                fx.Template = template;
                PatchSession session = fx.Session();
                WriteReport report = session.Apply(Want(session, depth, !depth));
                Check.False(report.Ok, "refused");
                Check.Contains("feature-flags marker", report.Message, "naming the marker");
                Check.False(File.Exists(ApeActOf(fx)), "no ape.act");
            }
        }

        // -- torpedo faults' settings ------------------------------------------

        static PatchState WithTorpedoSettings(PatchState s)
        {
            s.TorpedoRate = 2.5;
            s.TorpedoCourse = false;
            s.TorpedoPattern = false;
            return s;
        }

        static void HoldsTorpedoSettings(PatchState got, string what)
        {
            Check.Equal(2.5, got.TorpedoRate, what + ": rate");
            Check.False(got.TorpedoCourse, what + ": course");
            Check.True(got.TorpedoDepth, what + ": depth");
            Check.True(got.TorpedoPistol, what + ": pistol");
            Check.False(got.TorpedoPattern, what + ": pattern");
            Check.True(got.TorpedoPropulsion, what + ": propulsion and launch");
        }

        public static void Test_TorpedoSettingsReadBackAndSurviveDepthStressChanges()
        {
            Fixtures.Install fx = Fixtures.Stock(true);
            PatchSession session = fx.Session();
            WriteReport report = session.Apply(WithTorpedoSettings(Want(session, false, true)));
            Check.True(report.Ok, report.Message);
            HoldsTorpedoSettings(fx.Session().Current, "alone");

            Apply(fx, true, true);
            HoldsTorpedoSettings(fx.Session().Current, "with depth stress added");
            Apply(fx, false, true);
            HoldsTorpedoSettings(fx.Session().Current, "and taken out again");
        }

        public static void Test_EachTorpedoGroupIsWrittenAndReadBackAsItself()
        {
            for (int off = 0; off < 5; off++)
            {
                Fixtures.Install fx = Fixtures.Stock(true);
                PatchSession session = fx.Session();
                PatchState want = Want(session, false, true);
                TorpedoFaults.Groups[off].Set(want, false);
                Check.True(session.Apply(want).Ok, "applied");

                byte[] image = File.ReadAllBytes(ApeActOf(fx));
                ApeActStruct s = fx.Manifest.TorpedoFaultsStruct;
                string[] fields = { "course", "depth", "pistol", "pattern", "propulsion" };
                PatchState got = fx.Session().Current;
                bool[] read = { got.TorpedoCourse, got.TorpedoDepth, got.TorpedoPistol,
                                got.TorpedoPattern, got.TorpedoPropulsion };
                for (int i = 0; i < 5; i++)
                {
                    Check.Equal(i == off ? 0u : 1u, BitConverter.ToUInt32(image, s.Offset + s.FieldAt(fields[i])),
                        fields[i] + " in ape.act with " + fields[off] + " off");
                    Check.Equal(i != off, read[i], fields[i] + " read back with " + fields[off] + " off");
                    Check.Equal(i != off, TorpedoFaults.Groups[i].On(got), "and as the window shows it");
                }
            }
        }

        public static void Test_EveryStepOfTheTorpedoRateReadsBackExactly()
        {
            Fixtures.Install fx = Fixtures.Stock(true);
            for (int tenths = 1; tenths <= 30; tenths++)
            {
                PatchSession session = fx.Session();
                PatchState want = Want(session, false, true);
                want.TorpedoRate = tenths / 10.0;
                WriteReport report = session.Apply(want);
                Check.True(report.Ok, report.Message);
                PatchSession after = fx.Session();
                Check.Equal(tenths / 10.0, after.Current.TorpedoRate, "the rate");
                Check.True(after.Plan(after.Current.Clone()).Empty, "and nothing is left to apply");
            }
        }

        public static void Test_OnlyTheTorpedoFieldsAndTheFlagsDifferFromTheTemplate()
        {
            Fixtures.Install fx = Fixtures.Stock(true);
            PatchSession session = fx.Session();
            Check.True(session.Apply(WithTorpedoSettings(Want(session, false, true))).Ok, "applied");
            byte[] template = fx.ApeActTemplate(), image = File.ReadAllBytes(ApeActOf(fx));
            Check.Equal(template.Length, image.Length, "same size");
            ApeActStruct[] mine = { fx.Manifest.FeatureFlagsStruct, fx.Manifest.TorpedoFaultsStruct };
            int outside = 0;
            for (int i = 0; i < image.Length; i++)
            {
                bool inside = false;
                foreach (ApeActStruct s in mine)
                    if (i >= s.Offset + s.FieldsStart && i < s.Offset + s.Size) inside = true;
                if (!inside && image[i] != template[i]) outside++;
            }
            Check.Equal(0, outside, "bytes changed outside the two structs' fields");
        }

        public static void Test_AChangedTorpedoSettingIsAboutTorpedoFaultsOnly()
        {
            Fixtures.Install fx = Fixtures.Stock(true);
            Apply(fx, true, true);
            PatchSession session = fx.Session();
            WritePlan plan = session.Plan(WithTorpedoSettings(Want(session, true, true)));
            Check.True(plan.Touches(TorpedoFaults.PatchId), "torpedo faults change");
            Check.False(plan.Touches(DepthStress.PatchId), "depth stress doesn't");
        }

        public static void Test_ATorpedoRateOutOfRangeIsRefused()
        {
            foreach (double rate in new double[] { 0, 0.05, 3.1, -1, double.NaN })
            {
                Fixtures.Install fx = Fixtures.Stock(true);
                PatchSession session = fx.Session();
                PatchState want = Want(session, false, true);
                want.TorpedoRate = rate;
                WriteReport report = session.Apply(want);
                Check.False(report.Ok, "refused");
                Check.Contains("0.1 to 3.0", report.Message, "with the range");
                Check.False(File.Exists(ApeActOf(fx)), "nothing written");
            }
        }

        public static void Test_AWrongTorpedoMarkerRefusesTorpedoFaultsOnly()
        {
            Fixtures.Install fx = Fixtures.Stock(true);
            byte[] template = (byte[])fx.ApeActTemplate().Clone();
            template[fx.Manifest.TorpedoFaultsStruct.Offset + 3] ^= 0x20;
            fx.Template = template;
            PatchSession session = fx.Session();
            WriteReport report = session.Apply(Want(session, false, true));
            Check.False(report.Ok, "refused");
            Check.Contains("torpedo-faults marker", report.Message, "naming the marker");
            Check.False(File.Exists(ApeActOf(fx)), "no ape.act");
            Check.True(session.Apply(Want(session, true, false)).Ok, "depth stress alone still works");
        }

        // -- an ape.act from before the flags ----------------------------------

        public static void Test_TheReleasedV115ApeActReadsBackAsDepthStressAloneWithItsValues()
        {
            // The file the released v1.15 patcher deploys, with values of its own
            // in every field.
            byte[] released = File.ReadAllBytes(Fixtures.ReleasedApeAct());
            Fixtures.Install fx = Fixtures.Stock(true);
            Check.Equal(-1, ApeAct.Locate(released, fx.Manifest.FeatureFlagsStruct), "it has no flags");
            File.WriteAllBytes(ApeActOf(fx), released);

            PatchSession session = fx.Session();
            Check.True(session.Install.Applied(DepthStress.PatchId), "depth stress is applied");
            Check.False(session.Install.Applied(TorpedoFaults.PatchId), "torpedo faults aren't");
            HoldsTheReleasedValues(session.Current, "read back");
            Check.False(session.Current.TorpedoFaultsApplied, "torpedo faults are off");

            // Applying again replaces it with this build's, as an upgrade does.
            WritePlan plan = session.Plan(session.Current.Clone());
            Check.True(plan.Touches(DepthStress.PatchId), "due a rewrite");
            Check.Equal(1, plan.FeatureCount, "which is about depth stress only");
            Check.True(session.Apply(session.Current.Clone()).Ok, "applying");
            Holds(fx, true, false, "after the upgrade");
            HoldsTheReleasedValues(fx.Session().Current, "after the upgrade");
        }

        static void HoldsTheReleasedValues(PatchState got, string what)
        {
            Check.True(got.DepthApplied, what + ": on");
            Check.Equal(205.0, got.Tier2Depth, what + ": tier-2 depth");
            Check.Equal(1.25, got.Leakage1, what + ": tier-1 leakage");
            Check.Equal(3.5, got.Leakage2, what + ": tier-2 leakage");
            Check.Equal(40.0, got.FloodThreshold, what + ": flooding threshold");
            Check.Equal(7.5, got.MotorDamage, what + ": motor damage");
            Check.Equal(1.75, got.HullMult1, what + ": tier-1 multiplier");
            Check.Equal(2.25, got.HullMult2, what + ": tier-2 multiplier");
        }

        // -- h.sie's clock code ------------------------------------------------

        public static void Test_TheClockCaveFollowsDepthStressOnly()
        {
            Fixtures.Install fx = Fixtures.KcShaped();
            byte[] stock = fx.ExeBytes();
            Apply(fx, false, true);
            Check.Bytes(stock, fx.ExeBytes(), "torpedo faults alone leave sh3.exe alone");

            Apply(fx, true, true);
            Check.Equal(ClockCaveState.Applied, fx.Session().Install.ClockCave.State, "depth stress adds the cave");

            Apply(fx, false, true);
            Check.Bytes(stock, fx.ExeBytes(), "and takes it out, with torpedo faults still on");
            Holds(fx, false, true, "torpedo faults stay");
        }

        // -- rollback ----------------------------------------------------------

        public static void Test_AFailedWritePutsBothFeaturesBackAsTheyWere()
        {
            // From each deployed state to each other one that rewrites the file, on
            // an exe that needs the clock cave, so sh3.exe is part of it.
            bool[][] states = { new bool[] { true, false }, new bool[] { false, true }, new bool[] { true, true } };
            foreach (bool[] from in states)
                foreach (bool[] to in states)
                {
                    if (from == to) continue;
                    Fixtures.Install fx = Fixtures.KcShaped();
                    Apply(fx, from[0], from[1]);
                    byte[] exe = fx.ExeBytes();
                    byte[] apeAct = File.ReadAllBytes(ApeActOf(fx));

                    PatchSession session = fx.Session();
                    int calls = 0;
                    session.WriteApeActBytes = delegate(string path, byte[] bytes)
                    {
                        if (++calls > 1) { File.WriteAllBytes(path, bytes); return; }
                        File.WriteAllBytes(path, new byte[] { 1, 2, 3 });   // a partial file
                        throw new IOException("disk full");
                    };
                    WriteReport report = session.Apply(Want(session, to[0], to[1]));
                    Check.False(report.Ok, "the commit fails");
                    Check.Contains("disk full", report.Message, "naming the failure");
                    Check.Bytes(exe, fx.ExeBytes(), "sh3.exe put back");
                    Check.Bytes(apeAct, File.ReadAllBytes(ApeActOf(fx)), "ape.act put back");
                    Holds(fx, from[0], from[1], "after the failure");
                }
        }

        public static void Test_AFailedFirstDeployOfTorpedoFaultsLeavesNothing()
        {
            Fixtures.Install fx = Fixtures.Stock(true);
            PatchSession session = fx.Session();
            session.WriteApeActBytes = delegate(string path, byte[] bytes)
            {
                File.WriteAllBytes(path, new byte[] { 1, 2, 3 });
                throw new IOException("disk full");
            };
            Check.False(session.Apply(Want(session, false, true)).Ok, "the commit fails");
            Holds(fx, false, false, "after the failure");
        }
    }
}
