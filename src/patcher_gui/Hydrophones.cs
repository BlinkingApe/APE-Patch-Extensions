// Real hydrophones: its settings in ape.act (ADR-0006), and what the window says
// about it. The texts are here rather than in the form so that they are held by
// test.

using System;
using System.Collections.Generic;
using System.IO;
using System.Security.Cryptography;

namespace ApePatcher
{
    /// <summary>Whose propeller sounds the game folder has: APE has a beat chart for
    /// OAE's and for GWX-KC's.</summary>
    public enum PropellerSounds { Other, Oae, Kc }

    public static class Hydrophones
    {
        public const string PatchId = "hydrophones";
        public const string PatchName = "Real Hydrophones";
        public const string NotepadLabel = "Keep the game's notepad";
        public const string ChartLabel = "Show the propeller beat chart";

        /// <summary>The recordings of merchants' and warships' propellers, and their
        /// SHA-256 in OAE. The game side
        /// asks the same question of the same files.</summary>
        static readonly string[][] OaeRecordings =
        {
            new string[] { @"data\Sound\Propeller_4_hyd.wav", "2cb80b2b868937b2e2ee3f87af38713c4f762b5810e616dede63f0f5eaae4c2b" },
            new string[] { @"data\Sound\Propeller_5_hyd.wav", "dee2de4baddd1d24ab367fbde49ad40e8b7d8f85c554327fe3f533381fc0afc6" },
        };

        /// <summary>The same in GWX-KC, which has a chart and high tones of its own.</summary>
        static readonly string[][] KcRecordings =
        {
            new string[] { @"data\Sound\Propeller_4_hyd.wav", "a3a15e1e3ffc2e7553afb4b3f5d2296ff2b52b2beecd611d1d0c56f7f01c4e10" },
            new string[] { @"data\Sound\Propeller_5_hyd.wav", "fbd192fbfde4129d56e6235f1573f0dc7f9e6c814587f49159dcc00b9a428ad3" },
        };

        // What lies at the station, in the struct's field "notepad".
        const uint Chart = 0, Notepad = 1, Nothing = 2;

        /// <summary>h.sie's Hydrophone Fix in his table of switches. APE reads it for
        /// a word of advice and never writes it.</summary>
        public const int HsieFixFlag = 6;

        /// <summary>The Night Surface Attack Project. With it in the game folder it
        /// decides what the water does to sound; without it the game's own waves
        /// do. The game side asks the same question of the same file.</summary>
        public const string NsapFile = "sh5.act";

        public const string UbootHydrophonesFile = "UbootHydro.act";

        /// <summary>The separate Real Hydrophones mod, by its name and its old
        /// one.</summary>
        public static readonly string[] SeparateModFiles = { "real-hydrophones.act", "oae-hydrophones.act" };

        public const string Tip =
            "Changes how far your own boat hears, at the wheel and through the crew. Enemy "
            + "hydrophones don't change. Takes effect the next time you start SH3.";

        public const string NotepadTip =
            "Too gamey and cheaty: the game's notepad at the hydrophone tells you where the ship is. "
            + "APE hides it. Tick this if you want it back.";

        public const string HsieFixAdvice =
            "Turn off h.sie's Hydrophone Fix in HsieOptionsSelector: Real Hydrophones replaces it "
            + "completely, and without the annoying 10 second delay before hydrophones work.";

        public const string ChartTip =
            "A German sheet at the hydrophone that tells a ship's speed by its propeller beats. Pull it down by its "
            + "tab at the top left, and count at normal game speed. Merchants: count every beat for 15 seconds, and read "
            + "\"meist\" (most often), with the range for 9 ships in 10 beside it. It rests on the usual speeds in OAE's "
            + "campaign and is weaker in single missions. Warships: count only the strong beats for 30 seconds, and read "
            + "the column of the kind of ship; some classes are far off. Once you have measured a ship's speed, find it in "
            + "the row of your count and read on in that column, or between two columns.";

        public const string KcChartTip =
            "A German sheet at the hydrophone that tells a ship's speed by its propeller beats. Pull it down by its "
            + "tab at the top left, and count at normal game speed, for 30 seconds. GWX-KC's propellers beat fast and "
            + "evenly, so count every fourth beat, on merchants and warships alike: \"one two three ONE, one two three "
            + "TWO\". With the volume knob turned right, every fourth beat is heavier: count that one. Merchants: read \"meist\" (most often), with the range for 9 ships in 10 beside it. It rests on the "
            + "usual speeds in KC's campaign and is weaker in single missions. Warships: read the column of the kind of "
            + "ship; some classes are far off. Once you have measured a ship's speed, find it in the row of your count "
            + "and read on in that column, or between two columns.";

        public const string NoChartNote =
            "No propeller beat chart: it is made for the propeller sounds of OAE and GWX-KC, and your game has others.";

        /// <summary>Said for OAE's recordings only.</summary>
        public const string HighTonesNote =
            "Real High Tones: turn the volume knob right (Shift + mouse wheel) and propellers get the high tones of "
            + "real ships. The knob is a switch now: left is the game's own sound, equally loud.";

        public const string KcHighTonesNote =
            "Real High Tones: click the right side of the volume knob (the left one of the two) and propellers get the high tones of real ships, "
            + "every fourth beat heavier, the one to count for the chart. Click its left side for the game's own sound, "
            + "equally loud. The knob is only this switch now, no longer a volume control.";

        const string LaunchNote = "Takes effect the next time you start SH3.";

        /// <summary>Writes the desired settings into the struct in `image`. Throws if
        /// the marker doesn't check out. The detailed log shows what the crew can't
        /// know, so it is never switched on here.</summary>
        public static void Write(byte[] image, ApeActStruct s, PatchState d)
        {
            ApeAct.Require(image, s);
            ApeAct.PutFlag(image, s, "on", true);
            uint lies = d.HydrophonesNotepad ? Notepad : d.HydrophonesChart ? Chart : Nothing;
            BitConverter.GetBytes(lies).CopyTo(image, s.Offset + s.FieldAt("notepad"));
            ApeAct.PutFlag(image, s, "log", false);
        }

        /// <summary>Reads the struct back. Without one, as in an ape.act from v1.16
        /// or earlier, the feature is off.</summary>
        public static void Read(byte[] image, ApeActStruct s, PatchState into)
        {
            int at = ApeAct.Locate(image, s);
            into.HydrophonesApplied = at >= 0 && ApeAct.GetFlag(image, at, s, "on");
            uint lies = into.HydrophonesApplied ? BitConverter.ToUInt32(image, at + s.FieldAt("notepad")) : Chart;
            into.HydrophonesNotepad = lies == Notepad;
            into.HydrophonesChart = lies != Nothing;
        }

        /// <summary>The tooltip over the chart's box.</summary>
        public static string ChartTipFor(PropellerSounds sounds)
        {
            return sounds == PropellerSounds.Kc ? KcChartTip : ChartTip;
        }

        public static PropellerSounds SoundsIn(string gameFolder)
        {
            return Has(gameFolder, OaeRecordings) ? PropellerSounds.Oae
                : Has(gameFolder, KcRecordings) ? PropellerSounds.Kc : PropellerSounds.Other;
        }

        static bool Has(string gameFolder, string[][] recordings)
        {
            try
            {
                foreach (string[] r in recordings)
                    using (FileStream f = File.OpenRead(Path.Combine(gameFolder, r[0])))
                    using (SHA256 sha = SHA256.Create())
                        if (BitConverter.ToString(sha.ComputeHash(f)).Replace("-", "").ToLowerInvariant() != r[1]) return false;
                return true;
            }
            catch (IOException) { return false; }
            catch (UnauthorizedAccessException) { return false; }
        }

        /// <summary>The other hydrophone mod in the game folder that APE leaves the
        /// hydrophones to, as the window names it; null when there is none.</summary>
        static string OtherMod(InstallReport install, out string remove)
        {
            remove = "Remove that mod";
            if (install.HasUbootHydrophones) return "Uboot Hydrophones is";
            if (install.SeparateHydrophones.Count == 0) return null;
            remove = install.SeparateHydrophones.Count == 1 ? "Remove that file" : "Remove those files";
            return "the separate Real Hydrophones mod ("
                + string.Join(" and ", install.SeparateHydrophones.ToArray()) + ") is";
        }

        /// <summary>Whether the box can be used. It stays usable while the feature is
        /// applied, so that the player can always switch it off.</summary>
        public static bool Usable(InstallReport install)
        {
            string remove;
            return install.Supported && install.Available(PatchId)
                && (install.Applied(PatchId) || OtherMod(install, out remove) == null);
        }

        /// <summary>The line under the title: the first that fits.</summary>
        public static string Status(InstallReport install, PatchState d)
        {
            if (!install.Supported) return "Unavailable — APE does not recognise this install.";
            if (!install.Available(PatchId))
                return "Unavailable — this build of APE carries no hydrophones module.";
            string remove, other = OtherMod(install, out remove);
            if (other != null && install.Applied(PatchId))
                return "On, but doing nothing — " + other + " in your game folder, and APE leaves the "
                    + "hydrophones to it. " + remove + ", or untick this.";
            if (other != null)
                return "Unavailable — " + other + " in your game folder, and APE leaves the "
                    + "hydrophones to it. To use APE's instead, " + char.ToLowerInvariant(remove[0])
                    + remove.Substring(1) + " and reopen APE.";
            if (!d.HydrophonesApplied) return "Not applied — your hydrophones work as the game has them.";
            return install.Applied(PatchId)
                ? "APE is applied. Unchecking it and applying puts the game's own hearing back."
                : "Slow down to hear further. " + LaunchNote;
        }

        /// <summary>The warning under the section, or an empty text.</summary>
        public static string Warning(InstallReport install, PatchState d)
        {
            return install.Supported && d.HydrophonesApplied && install.HsieHydrophoneFixOn ? HsieFixAdvice : "";
        }

        public static ReviewGroup Review(InstallReport install, WritePlan plan, PatchState d)
        {
            ReviewGroup g = new ReviewGroup();
            g.Title = PatchName;
            if (!d.HydrophonesApplied)
            {
                Say(g, "Your hydrophones work as the game has them again, and the notepad is back.");
                if (!install.HsieHydrophoneFixOn)
                    Say(g, "If you turned h.sie's Hydrophone Fix off for this, turn it on again.");
                Say(g, LaunchNote);
                return g;
            }
            if (plan.ApeAct != null && plan.ApeAct.Refusal != null)
                g.Lines.Add(new ReviewLine("APE cannot set the hydrophones up from this build, so Apply will refuse.", true));
            Say(g, "The slower you go, the further you hear, at the wheel and through the crew.");
            Say(g, "Fast ships and groups of ships are heard further away than slow or single ones. "
                + "The crew now hears slow warships too. (fixed existing bug)");
            Say(g, "360° sounds: you hear ships from every direction, loudest on the ship's actual bearing.");
            Say(g, "With the diesels driving the boat, you hear nothing.");
            Say(g, "You'll hear less at periscope depth, more at 20 m"
                + (install.HasNsap ? "; with NSAP, higher waves obstruct your hearing, so go down to 40 m in storms." : "."));
            Say(g, "GHG is uncompensated ahead and astern (you won't know if the ship is there); KDB and "
                + "Balkongerät uncompensated astern; KDB can distinguish ships ahead when they are near enough.");
            Say(g, install.HasNsap
                ? "The layer and the waves of the Night Surface Attack Project weaken what you hear."
                : "Waves weaken what you hear, at any depth.");
            Say(g, d.HydrophonesNotepad
                ? "The game's notepad stays, and shows when the wheel is on a ship."
                : "No more notepad: too gamey and cheaty, it tells you where the ship is.");
            if (d.HydrophonesChart && !d.HydrophonesNotepad)
                Say(g, install.Propellers != PropellerSounds.Other
                    ? "In its place there is a pull-down chart that tells a ship's speed by its propeller beats."
                    : NoChartNote);
            if (install.Propellers == PropellerSounds.Oae) Say(g, HighTonesNote);
            if (install.Propellers == PropellerSounds.Kc) Say(g, KcHighTonesNote);
            Say(g, "Enemy hydrophones don't change.");
            Say(g, "Safe to enable and disable, during patrols or otherwise.");
            Say(g, "If your game's files are not as APE expects, your hydrophones stay as they are, and "
                + "ape_act.log in the game folder says why.");
            string advice = Warning(install, d);
            if (advice.Length > 0) g.Lines.Add(new ReviewLine(advice, true));
            Say(g, LaunchNote);
            return g;
        }

        static void Say(ReviewGroup g, string text) { g.Lines.Add(new ReviewLine(text, false)); }
    }
}
