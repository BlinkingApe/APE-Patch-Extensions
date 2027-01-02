// Real hydrophones in ape.act (ADR-0006), beside depth stress and torpedo faults:
// its own struct with its own on/off switch, so that a file from v1.16 reads as it
// always did. And what the window says about it.

using System;
using System.Collections.Generic;
using System.IO;
using ApePatcher;

namespace ApePatcher.Tests
{
    static class HydrophonesTests
    {
        static string ApeActOf(Fixtures.Install fx) { return Path.Combine(fx.Dir, "ape.act"); }

        /// <summary>The features by the bits of `on`: 1 depth stress, 2 torpedo
        /// faults, 4 real hydrophones. Each has settings of its own.</summary>
        static PatchState Want(PatchSession session, int on)
        {
            PatchState s = session.Current.Clone();
            s.DepthApplied = (on & 1) != 0;
            s.TorpedoFaultsApplied = (on & 2) != 0;
            s.HydrophonesApplied = (on & 4) != 0;
            if (s.DepthApplied) { s.Tier2Depth = 205; s.MotorDamage = 7.5; s.HullMult2 = 2.25; }
            if (s.TorpedoFaultsApplied) { s.TorpedoRate = 2.5; s.TorpedoCourse = false; }
            if (s.HydrophonesApplied) s.HydrophonesNotepad = true;
            return s;
        }

        static void Apply(Fixtures.Install fx, int on)
        {
            PatchSession session = fx.Session();
            WriteReport report = session.Apply(Want(session, on));
            Check.True(report.Ok, report.Message);
        }

        static uint Field(Fixtures.Install fx, ApeActStruct s, string field)
        {
            return BitConverter.ToUInt32(File.ReadAllBytes(ApeActOf(fx)), s.Offset + s.FieldAt(field));
        }

        static void Holds(Fixtures.Install fx, int on, string what)
        {
            Check.Equal(on != 0, File.Exists(ApeActOf(fx)), what + ": ape.act there");
            if (on != 0)
            {
                Check.Equal((on & 1) != 0 ? 1u : 0u, Field(fx, fx.Manifest.FeatureFlagsStruct, "depth_stress"), what + ": depth stress flag");
                Check.Equal((on & 2) != 0 ? 1u : 0u, Field(fx, fx.Manifest.FeatureFlagsStruct, "torpedo_faults"), what + ": torpedo faults flag");
                Check.Equal((on & 4) != 0 ? 1u : 0u, Field(fx, fx.Manifest.HydrophonesStruct, "on"), what + ": hydrophones on");
                Check.Equal((on & 4) != 0 ? 1u : 0u, Field(fx, fx.Manifest.HydrophonesStruct, "notepad"), what + ": notepad");
                Check.Equal(0u, Field(fx, fx.Manifest.HydrophonesStruct, "log"), what + ": never the detailed log");
            }
            PatchSession after = fx.Session();
            Check.Equal((on & 1) != 0, after.Current.DepthApplied, what + ": depth stress reads back");
            Check.Equal((on & 2) != 0, after.Current.TorpedoFaultsApplied, what + ": torpedo faults read back");
            Check.Equal((on & 4) != 0, after.Current.HydrophonesApplied, what + ": hydrophones read back");
            Check.Equal((on & 4) != 0, after.Install.Applied(Hydrophones.PatchId), what + ": and count as applied");
            if ((on & 1) != 0)
            {
                Check.Equal(205.0, after.Current.Tier2Depth, what + ": tier-2 depth");
                Check.Equal(7.5, after.Current.MotorDamage, what + ": motor damage");
                Check.Equal(2.25, after.Current.HullMult2, what + ": multiplier");
            }
            if ((on & 2) != 0)
            {
                Check.Equal(2.5, after.Current.TorpedoRate, what + ": fault rate");
                Check.False(after.Current.TorpedoCourse, what + ": course");
                Check.True(after.Current.TorpedoPistol, what + ": pistol");
            }
            Check.Equal((on & 4) != 0, after.Current.HydrophonesNotepad, what + ": the notepad reads back");
            Check.True(after.Plan(after.Current.Clone()).Empty, what + ": and nothing is left to apply");
        }

        // -- settings and files ------------------------------------------------

        public static void Test_HydrophonesAreOffInAFreshStateAndAStockInstall()
        {
            Check.False(new PatchState().HydrophonesApplied, "off by default");
            Check.False(new PatchState().HydrophonesNotepad, "and the notepad isn't kept");
            Check.True(new PatchState().HydrophonesChart, "but the beat chart would be there");
            Holds(Fixtures.Stock(true), 0, "a stock install");
        }

        public static void Test_EveryCombinationOfTheThreeIsReachedFromEveryOther()
        {
            for (int from = 0; from < 8; from++)
                for (int to = 0; to < 8; to++)
                {
                    if (from == to) continue;
                    Fixtures.Install fx = Fixtures.Stock(true);
                    Apply(fx, from);
                    Holds(fx, from, "state " + Fmt.Int(from));
                    Apply(fx, to);
                    Holds(fx, to, "state " + Fmt.Int(from) + " to " + Fmt.Int(to));
                }
        }

        public static void Test_SwitchingHydrophonesChangesNothingButTheirOwnFields()
        {
            for (int others = 1; others < 4; others++)
            {
                Fixtures.Install fx = Fixtures.Stock(true);
                Apply(fx, others);
                byte[] without = File.ReadAllBytes(ApeActOf(fx));
                Apply(fx, others | 4);
                byte[] with = File.ReadAllBytes(ApeActOf(fx));
                ApeActStruct s = fx.Manifest.HydrophonesStruct;
                int outside = 0;
                for (int i = 0; i < with.Length; i++)
                    if (with[i] != without[i] && (i < s.Offset + s.FieldsStart || i >= s.Offset + s.Size)) outside++;
                Check.Equal(0, outside, "bytes changed outside the struct's fields");
                Apply(fx, others);
                Check.Bytes(without, File.ReadAllBytes(ApeActOf(fx)), "and switching it off undoes just that");
            }
        }

        public static void Test_EachChangeOfTheHydrophonesIsCountedForThemOnly()
        {
            Fixtures.Install fx = Fixtures.Stock(true);
            Apply(fx, 3);
            PatchSession session = fx.Session();
            WritePlan plan = session.Plan(Want(session, 7));
            Check.True(plan.Touches(Hydrophones.PatchId), "hydrophones change");
            Check.False(plan.Touches(DepthStress.PatchId), "depth stress doesn't");
            Check.False(plan.Touches(TorpedoFaults.PatchId), "torpedo faults don't");
            Check.Equal(1, plan.FeatureCount, "one feature");
            Check.Equal("Written: Real Hydrophones (ape.act deployed).", session.Apply(Want(session, 7)).Message, "and one is named");

            PatchSession notepad = fx.Session();
            PatchState hide = notepad.Current.Clone();
            hide.HydrophonesNotepad = false;
            WritePlan setting = notepad.Plan(hide);
            Check.True(setting.Touches(Hydrophones.PatchId) && setting.FeatureCount == 1, "the notepad is about them alone");

            PatchSession off = fx.Session();
            Check.Equal("Written: Real Hydrophones (switched off in ape.act).", off.Apply(Want(off, 3)).Message, "the file stays");
            Apply(fx, 4);
            PatchSession last = fx.Session();
            Check.Equal("Written: Real Hydrophones (ape.act removed).", last.Apply(Want(last, 0)).Message, "the last one takes it out");
        }

        public static void Test_AWrongHydrophonesMarkerRefusesHydrophonesOnly()
        {
            Fixtures.Install fx = Fixtures.Stock(true);
            byte[] template = (byte[])fx.ApeActTemplate().Clone();
            template[fx.Manifest.HydrophonesStruct.Offset + 3] ^= 0x20;
            fx.Template = template;
            PatchSession session = fx.Session();
            WriteReport report = session.Apply(Want(session, 4));
            Check.False(report.Ok, "refused");
            Check.Contains("hydrophones marker", report.Message, "naming the marker");
            Check.False(File.Exists(ApeActOf(fx)), "no ape.act");
            Check.True(session.Apply(Want(session, 3)).Ok, "the other two still work");
        }

        // -- an ape.act from v1.16 ----------------------------------------------

        static byte[] ReleasedV116()
        {
            // What the released v1.16 patcher deploys, with values of its own in
            // every field of depth stress, and a fault rate of 2.5 without Course
            // and Pattern.
            return File.ReadAllBytes(Path.Combine(Fixtures.RepoRoot(), @"tests\patcher_gui\fixtures\ape-v1.16.act"));
        }

        static void HoldsTheV116Values(PatchState got, string what)
        {
            Check.True(got.DepthApplied, what + ": depth stress on");
            Check.Equal(205.0, got.Tier2Depth, what + ": tier-2 depth");
            Check.Equal(1.25, got.Leakage1, what + ": tier-1 leakage");
            Check.Equal(3.5, got.Leakage2, what + ": tier-2 leakage");
            Check.Equal(40.0, got.FloodThreshold, what + ": flooding threshold");
            Check.Equal(7.5, got.MotorDamage, what + ": motor damage");
            Check.Equal(1.75, got.HullMult1, what + ": tier-1 multiplier");
            Check.Equal(2.25, got.HullMult2, what + ": tier-2 multiplier");
            Check.True(got.TorpedoFaultsApplied, what + ": torpedo faults on");
            Check.Equal(2.5, got.TorpedoRate, what + ": rate");
            Check.False(got.TorpedoCourse, what + ": course");
            Check.True(got.TorpedoDepth, what + ": depth");
            Check.True(got.TorpedoPistol, what + ": pistol");
            Check.False(got.TorpedoPattern, what + ": pattern");
            Check.True(got.TorpedoPropulsion, what + ": propulsion and launch");
        }

        public static void Test_TheReleasedV116ApeActReadsBackAsThePlayerLeftIt()
        {
            byte[] released = ReleasedV116();
            Fixtures.Install fx = Fixtures.Stock(true);
            Check.Equal(-1, ApeAct.Locate(released, fx.Manifest.HydrophonesStruct), "it knows no hydrophones");
            File.WriteAllBytes(ApeActOf(fx), released);

            PatchSession session = fx.Session();
            HoldsTheV116Values(session.Current, "read back");
            Check.False(session.Current.HydrophonesApplied, "hydrophones are off");
            Check.False(session.Install.Applied(Hydrophones.PatchId), "and not applied");

            WritePlan plan = session.Plan(session.Current.Clone());
            Check.Equal(2, plan.FeatureCount, "due a rewrite, about the two it has");
            Check.False(plan.Touches(Hydrophones.PatchId), "not about hydrophones");

            PatchState want = session.Current.Clone();
            want.HydrophonesApplied = true;
            Check.True(session.Apply(want).Ok, "applying with hydrophones added");
            PatchSession after = fx.Session();
            HoldsTheV116Values(after.Current, "after the upgrade");
            Check.True(after.Current.HydrophonesApplied, "with hydrophones");
        }

        public static void Test_TheThreeOlderStructsAreByteForByteWhatV116Writes()
        {
            byte[] released = ReleasedV116();
            Fixtures.Install fx = Fixtures.Stock(true);
            File.WriteAllBytes(ApeActOf(fx), released);
            PatchSession session = fx.Session();
            Check.True(session.Apply(session.Current.Clone()).Ok, "applying");
            byte[] now = File.ReadAllBytes(ApeActOf(fx));
            foreach (ApeActStruct s in new ApeActStruct[] { fx.Manifest.FeatureFlagsStruct,
                fx.Manifest.DepthStressStruct, fx.Manifest.TorpedoFaultsStruct })
            {
                int at = ApeAct.Locate(released, s);
                Check.True(at >= 0, s.Id + " is in the released file");
                Check.Bytes(Fixtures.Slice(released, at, s.Size), Fixtures.Slice(now, s.Offset, s.Size), s.Id);
            }
        }

        // -- what the window says ----------------------------------------------

        static void Put(Fixtures.Install fx, string file) { File.WriteAllBytes(Path.Combine(fx.Dir, file), new byte[] { 0 }); }

        static void SetHsieFix(Fixtures.Install fx, bool on)
        {
            byte[] exe = fx.ExeBytes();
            exe[fx.Manifest.FlagTableOffset + Hydrophones.HsieFixFlag - 1] = on ? (byte)0xFF : (byte)0;
            File.WriteAllBytes(fx.Sh3Exe, exe);
        }

        static string StatusOf(Fixtures.Install fx, bool ticked)
        {
            PatchSession session = fx.Session();
            PatchState d = session.Current.Clone();
            d.HydrophonesApplied = ticked;
            return Hydrophones.Status(session.Install, d);
        }

        public static void Test_TheStatusLineFollowsTheTickAndTheInstall()
        {
            Fixtures.Install fx = Fixtures.Stock(true);
            Check.Equal("Not applied — your hydrophones work as the game has them.", StatusOf(fx, false), "not ticked");
            Check.Equal("Slow down to hear further. Takes effect the next time you start SH3.", StatusOf(fx, true), "ticked");
            Apply(fx, 4);
            Check.Equal("APE is applied. Unchecking it and applying puts the game's own hearing back.", StatusOf(fx, true), "applied");
        }

        public static void Test_AnotherHydrophoneModGreysTheBoxOutUnlessTheFeatureIsApplied()
        {
            string[][] cases =
            {
                new string[] { "UbootHydro.act", "Uboot Hydrophones is", "remove that mod" },
                new string[] { "real-hydrophones.act", "the separate Real Hydrophones mod (real-hydrophones.act) is", "remove that file" },
                new string[] { "oae-hydrophones.act", "the separate Real Hydrophones mod (oae-hydrophones.act) is", "remove that file" },
            };
            foreach (string[] c in cases)
            {
                Fixtures.Install fx = Fixtures.Stock(true);
                Put(fx, c[0]);
                Check.False(Hydrophones.Usable(fx.Session().Install), c[0] + ": greyed out");
                Check.Equal("Unavailable — " + c[1] + " in your game folder, and APE leaves the hydrophones to it. "
                    + "To use APE's instead, " + c[2] + " and reopen APE.", StatusOf(fx, false), c[0]);

                fx = Fixtures.Stock(true);
                Apply(fx, 5);
                Put(fx, c[0]);
                Check.True(Hydrophones.Usable(fx.Session().Install), c[0] + ": it can still be switched off");
                Check.Equal("On, but doing nothing — " + c[1] + " in your game folder, and APE leaves the hydrophones to it. "
                    + "R" + c[2].Substring(1) + ", or untick this.", StatusOf(fx, true), c[0] + ", applied");

                // Another feature's change doesn't drop the setting, and unticking works.
                PatchSession session = fx.Session();
                PatchState depth = session.Current.Clone();
                depth.Tier2Depth = 180;
                Check.True(session.Apply(depth).Ok, "a depth stress change");
                Check.True(fx.Session().Current.HydrophonesApplied, "the hydrophones stay on");
                Apply(fx, 1);
                Check.False(Hydrophones.Usable(fx.Session().Install), "off, and then greyed out");
            }

            Fixtures.Install both = Fixtures.Stock(true);
            Put(both, "real-hydrophones.act");
            Put(both, "oae-hydrophones.act");
            Check.Contains("(real-hydrophones.act and oae-hydrophones.act)", StatusOf(both, false), "both files are named");
            Put(both, "UbootHydro.act");
            Check.Contains("Uboot Hydrophones is", StatusOf(both, false), "Uboot Hydrophones comes first");
        }

        static List<string> LinesOf(Fixtures.Install fx, PatchState want, PatchSession session, out bool warned)
        {
            Review r = Review.Build(session.Install, session.Plan(want), want);
            Check.Equal(1, r.Groups.Count, "one feature changes");
            Check.Equal("Real Hydrophones", r.Groups[0].Title, "and it is named");
            List<string> lines = new List<string>();
            warned = false;
            foreach (ReviewLine l in r.Groups[0].Lines)
            {
                lines.Add(l.Text);
                if (l.Warn) warned = true;
            }
            return lines;
        }

        public static void Test_WhatWillChangeGoesByNsapAndTheNotepad()
        {
            const string nsap = "The layer and the waves of the Night Surface Attack Project weaken what you hear.";
            const string waves = "Waves weaken what you hear, at any depth.";
            const string hidden = "No more notepad: too gamey and cheaty, it tells you where the ship is.";
            const string dive = "You'll hear less at periscope depth, more at 20 m.";
            const string deeper = "You'll hear less at periscope depth, more at 20 m; with NSAP, higher waves obstruct your hearing, so go down to 40 m in storms.";
            const string kept = "The game's notepad stays, and shows when the wheel is on a ship.";
            foreach (bool has in new bool[] { false, true })
                foreach (bool keep in new bool[] { false, true })
                {
                    Fixtures.Install fx = Fixtures.Stock(true);
                    SetHsieFix(fx, false);
                    if (has) Put(fx, "sh5.act");
                    PatchSession session = fx.Session();
                    PatchState want = session.Current.Clone();
                    want.HydrophonesApplied = true;
                    want.HydrophonesNotepad = keep;
                    bool warned;
                    List<string> lines = LinesOf(fx, want, session, out warned);
                    Check.Equal(keep ? 12 : 13, lines.Count, "twelve lines, and one about the beat chart");
                    Check.Equal(has, lines.Contains(nsap), "the project's water");
                    Check.Equal(!has, lines.Contains(waves), "the game's waves");
                    Check.Equal(has, lines.Contains(deeper), "deeper helps against the project's waves");
                    Check.Equal(!has, lines.Contains(dive), "but not against the game's");
                    Check.Equal(keep, lines.Contains(kept), "the notepad kept");
                    Check.Equal(!keep, lines.Contains(hidden), "the notepad hidden");
                    Check.False(warned, "no warning");
                    Check.Equal("Takes effect the next time you start SH3.", lines[lines.Count - 1], "and when");
                }
        }

        // -- the beat chart ------------------------------------------------------

        public static void Test_ChartNotepadOrNothingIsWrittenAndReadBack()
        {
            // The notepad goes first, whatever the chart's box says. 0 is also what
            // v1.17 wrote without the notepad, so its players get the chart.
            object[][] cases =
            {
                new object[] { true, false, 0u },
                new object[] { false, false, 2u },
                new object[] { true, true, 1u },
                new object[] { false, true, 1u },
            };
            foreach (object[] c in cases)
            {
                Fixtures.Install fx = Fixtures.Stock(true);
                PatchSession session = fx.Session();
                PatchState want = session.Current.Clone();
                want.HydrophonesApplied = true;
                want.HydrophonesChart = (bool)c[0];
                want.HydrophonesNotepad = (bool)c[1];
                Check.True(session.Apply(want).Ok, "applying");
                Check.Equal((uint)c[2], Field(fx, fx.Manifest.HydrophonesStruct, "notepad"), "what lies there");
                PatchSession after = fx.Session();
                Check.Equal((uint)c[2] == 1u, after.Current.HydrophonesNotepad, "the notepad reads back");
                Check.Equal((uint)c[2] != 2u, after.Current.HydrophonesChart, "the chart reads back");
                Check.True(after.Plan(after.Current.Clone()).Empty, "nothing is left to apply");
            }
        }

        public static void Test_TheChartIsAnnouncedOnlyForThePropellerSoundItIsMadeFor()
        {
            const string there = "In its place there is a pull-down chart that tells a ship's speed by its propeller beats.";
            foreach (PropellerSounds sounds in new PropellerSounds[] { PropellerSounds.Other, PropellerSounds.Oae, PropellerSounds.Kc })
                foreach (bool chart in new bool[] { false, true })
                {
                    Fixtures.Install fx = Fixtures.Stock(true);
                    PatchSession session = fx.Session();
                    Check.Equal(PropellerSounds.Other, session.Install.Propellers, "a stock install has another sound, or none");
                    session.Install.Propellers = sounds;
                    bool has = sounds != PropellerSounds.Other;
                    PatchState want = session.Current.Clone();
                    want.HydrophonesApplied = true;
                    want.HydrophonesChart = chart;
                    bool warned;
                    List<string> lines = LinesOf(fx, want, session, out warned);
                    Check.Equal(chart && has, lines.Contains(there), "the chart");
                    Check.Equal(chart && !has, lines.Contains(Hydrophones.NoChartNote), "or why there is none");
                    Check.Equal(sounds == PropellerSounds.Oae, lines.Contains(Hydrophones.HighTonesNote), "OAE's high tones, with or without the chart");
                    Check.Equal(sounds == PropellerSounds.Kc, lines.Contains(Hydrophones.KcHighTonesNote), "KC's, which has no key for the knob");
                }
        }

        public static void Test_TheChartsTooltipTellsHowToCountInThisGame()
        {
            Check.Contains("count every beat for 15 seconds", Hydrophones.ChartTipFor(PropellerSounds.Oae), "OAE");
            string kc = Hydrophones.ChartTipFor(PropellerSounds.Kc);
            Check.Contains("count every fourth beat", kc, "KC");
            Check.False(kc.Contains("strong beats") || kc.Contains("OAE"), "nothing of OAE's way in KC");
        }

        public static void Test_AnotherPropellerSoundIsNotTakenForOneWeKnow()
        {
            string dir = Fixtures.Stock(true).Dir;
            Check.Equal(PropellerSounds.Other, Hydrophones.SoundsIn(dir), "no files");
            Directory.CreateDirectory(Path.Combine(dir, @"data\Sound"));
            foreach (int[] sizes in new int[][] { new int[] { 162244, 170816 }, new int[] { 191770, 153426 } })
            {
                File.WriteAllBytes(Path.Combine(dir, @"data\Sound\Propeller_4_hyd.wav"), new byte[sizes[0]]);
                File.WriteAllBytes(Path.Combine(dir, @"data\Sound\Propeller_5_hyd.wav"), new byte[sizes[1]]);
                Check.Equal(PropellerSounds.Other, Hydrophones.SoundsIn(dir), "the same sizes, other sounds");
            }
        }

        public static void Test_HsiesHydrophoneFixGetsAWordOfAdviceAndIsNeverWritten()
        {
            Fixtures.Install fx = Fixtures.Stock(true);
            SetHsieFix(fx, true);
            byte[] exe = fx.ExeBytes();
            PatchSession session = fx.Session();
            PatchState want = session.Current.Clone();
            Check.Equal("", Hydrophones.Warning(session.Install, want), "not while it is unticked");
            want.HydrophonesApplied = true;
            Check.Contains("Turn off h.sie's Hydrophone Fix in HsieOptionsSelector", Hydrophones.Warning(session.Install, want), "ticked");
            bool warned;
            Check.True(LinesOf(fx, want, session, out warned).Contains(Hydrophones.HsieFixAdvice) && warned, "in the list too");
            Check.True(session.Apply(want).Ok, "and Apply works all the same");
            Check.Bytes(exe, fx.ExeBytes(), "sh3.exe is as it was");
        }

        public static void Test_TurningHydrophonesOffRemindsOfHsiesFixOnlyWhileItIsOff()
        {
            foreach (bool fix in new bool[] { false, true })
            {
                Fixtures.Install fx = Fixtures.Stock(true);
                SetHsieFix(fx, fix);
                Apply(fx, 4);
                PatchSession session = fx.Session();
                PatchState off = session.Current.Clone();
                off.HydrophonesApplied = false;
                bool warned;
                List<string> lines = LinesOf(fx, off, session, out warned);
                Check.Contains("as the game has them again", lines[0], "what comes back");
                Check.Equal(!fix, lines.Contains("If you turned h.sie's Hydrophone Fix off for this, turn it on again."), "the reminder");
            }
        }
    }
}
