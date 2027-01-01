// ape.act, the file APE's runtime features live in (ADR-0006).
//
// The C++ build's ape.act is embedded in the patcher as a template. Enabling a
// runtime feature copies it into the game root with the feature flags and the
// player's numbers written into its marked structs; disabling the last one
// deletes it. This file holds the struct arithmetic only -- checking the
// markers, writing and reading the fields -- and PatchSession does every file
// operation.

using System;
using System.IO;
using System.Reflection;

namespace ApePatcher
{
    /// <summary>Depth stress's values in ape.act (depth-pressure-stress ticket
    /// 22).</summary>
    public static class DepthStress
    {
        public const string PatchId = "depth-stress";
        public const string PatchName = "Depth stress";

        // Tooltips (user stories 31, 32, 37). Here rather than in the form so the
        // wording the stories ask for is held by test.
        public const string LaunchNote =
            "Depth-stress settings take effect at the next game launch, not in a game "
            + "that is already running.";

        public const string Tier2DepthTip =
            "Depth stress begins at 100 m for every class. Tier 2, the harsher tier, begins "
            + "at this depth." + "\n"
            + "A class whose crush depth is shallower than this depth goes straight from "
            + "tier 1 to tier 3 (the IIB and XXIII). Below crush depth, tier 2's values keep "
            + "applying." + "\n" + LaunchNote;

        public const string LeakageTip =
            "Water rising in the electric engine room, as a percentage of the compartment "
            + "per game-minute. 0 turns leakage off." + "\n"
            + "The electric engine room must be crewed for its leakage to be pumped. An "
            + "uncrewed one keeps filling, to 80% at most." + "\n" + LaunchNote;

        public const string FloodThresholdTip =
            "How full the electric engine room may get, in percent, before running motors "
            + "start taking damage. This applies at any depth, whatever flooded the room."
            + "\n" + "Ordering stop protects the motors; so does pumping the room below this "
            + "level." + "\n" + LaunchNote;

        public const string MotorDamageTip =
            "How much of each electric motor's health is lost per game-second while the "
            + "room is at or above the flooding threshold and the motors are ordered to run "
            + "(ahead or astern). 0 turns motor damage off." + "\n"
            + "Ordering stop protects the motors. Motor damage never takes a motor past 90%, "
            + "so the crew can always repair it." + "\n" + LaunchNote;

        public const string HullMultTip =
            "Whatever hull damage the boat takes in this tier is multiplied by this. 1.0 "
            + "turns it off. Crush damage itself is never multiplied." + "\n" + LaunchNote;

        /// <summary>Writes the desired values into the struct in `image`, in
        /// runtime units. Throws if the marker doesn't check out.</summary>
        public static void Write(byte[] image, ApeActStruct s, PatchState d)
        {
            ApeAct.Require(image, s);
            ApeAct.Put(image, s, "tier2_depth_m", d.Tier2Depth);
            ApeAct.Put(image, s, "flood_threshold", PatchState.FloodFraction(d.FloodThreshold));
            ApeAct.Put(image, s, "motor_damage_per_s", PatchState.MotorDamagePerSecond(d.MotorDamage));
            ApeAct.Put(image, s, "t1_seep_per_s", PatchState.SeepPerSecond(d.Leakage1));
            ApeAct.Put(image, s, "t1_hull_mult", d.HullMult1);
            ApeAct.Put(image, s, "t2_seep_per_s", PatchState.SeepPerSecond(d.Leakage2));
            ApeAct.Put(image, s, "t2_hull_mult", d.HullMult2);
        }

        /// <summary>Reads the struct back into the model's game-term fields.
        /// False, leaving the model alone, if the struct can't be found.</summary>
        public static bool Read(byte[] image, ApeActStruct s, PatchState into)
        {
            int at = ApeAct.Locate(image, s);
            if (at < 0) return false;
            into.Tier2Depth = Math.Round(ApeAct.Get(image, at, s, "tier2_depth_m"), 2);
            into.Leakage1 = Math.Round(PatchState.LeakageFromSeep(ApeAct.Get(image, at, s, "t1_seep_per_s")), 2);
            into.Leakage2 = Math.Round(PatchState.LeakageFromSeep(ApeAct.Get(image, at, s, "t2_seep_per_s")), 2);
            into.FloodThreshold = Math.Round(PatchState.ThresholdFromFraction(ApeAct.Get(image, at, s, "flood_threshold")), 2);
            into.MotorDamage = Math.Round(PatchState.MotorDamageFromPerSecond(ApeAct.Get(image, at, s, "motor_damage_per_s")), 2);
            into.HullMult1 = Math.Round(ApeAct.Get(image, at, s, "t1_hull_mult"), 2);
            into.HullMult2 = Math.Round(ApeAct.Get(image, at, s, "t2_hull_mult"), 2);
            return true;
        }

        public const string MessageLabel = "Message in the game (leave empty for APE's own)";

        /// <summary>The template's own warning (extras.hpp), for the review; a test holds
        /// the two together.</summary>
        public const string DefaultMessage =
            "Water in the motor room, sir! Pump it out or stop the motors!";

        public const string MessageTip =
            "What the chief engineer says once when the water in the electric engine room comes "
            + "within 5 points of the flooding threshold and the motors are running." + "\n"
            + "There is no such message while Motor damage is 0." + "\n" + LaunchNote;

        /// <summary>The percentage of flood at which the chief engineer warns
        /// (src/mods/depth_stress/warning.cpp).</summary>
        public static double WarningLevel(PatchState d) { return Math.Max(d.FloodThreshold - 5, 1); }

        /// <summary>Writes the flooding warning and the note about the Silent Running
        /// Fix. An empty text leaves the template's default, and so does one that was
        /// never valid because motor damage is 0.</summary>
        public static void WriteExtras(byte[] image, ApeActStruct s, PatchState d)
        {
            ApeAct.Require(image, s);
            ApeAct.PutFlag(image, s, "silent_fix_by_ape", d.SilentFixByApe);
            string raw = d.MotorMessageRaw;
            if (d.MotorMessageEdited && DieselReport.Problem(d.MotorMessage) == null)
                raw = DieselReport.ToFile(d.MotorMessage.Trim());
            if (raw.Length == 0) return;
            int at = s.FieldAt("warning"), room = s.Size - at;
            if (raw.Length >= room) throw new PatchException("the flooding warning is too long");
            for (int i = 0; i < room; i++)
                image[s.Offset + at + i] = i < raw.Length ? (byte)raw[i] : (byte)0;
        }

        /// <summary>Reads them back; the warning from `template` where `image` has no
        /// such struct, as in an ape.act from v1.16 or earlier.</summary>
        public static void ReadExtras(byte[] image, byte[] template, ApeActStruct s, PatchState into)
        {
            int at = ApeAct.Locate(image, s);
            into.SilentFixByApe = at >= 0 && ApeAct.GetFlag(image, at, s, "silent_fix_by_ape");
            if (at < 0) { image = template; at = ApeAct.Locate(image, s); }
            if (at < 0) return;
            System.Text.StringBuilder raw = new System.Text.StringBuilder();
            for (int i = at + s.FieldAt("warning"); i < at + s.Size && image[i] != 0; i++) raw.Append((char)image[i]);
            into.MotorMessageRaw = raw.ToString();
            into.MotorMessage = DieselReport.FromFile(into.MotorMessageRaw);
        }
    }

    /// <summary>One of torpedo faults' groups, as the player sees it.</summary>
    public class TorpedoGroup
    {
        public string Name;
        public string Kinds;   // the faults in it, for "What will change"
        public string Tip;
        public Func<PatchState, bool> On;
        public Action<PatchState, bool> Set;
    }

    /// <summary>Torpedo faults' settings in ape.act
    /// (.scratch/torpedo-faults/PRD.md).</summary>
    public static class TorpedoFaults
    {
        public const string PatchId = "torpedo-faults";
        public const string PatchName = "Torpedo faults";

        // Wording the spec asks for, here so that it is held by test.
        public const string DudOptionNote =
            "Needs the game's 'Dud torpedoes' realism option. With it off, no torpedo fails.";

        public const string LaunchNote =
            "Torpedo faults take effect at the next game launch, not in a game that is "
            + "already running.";

        const string ReturnsTip =
            "These are the faults that can bring a torpedo back to your own boat. Switch off "
            + "both Course and Pattern to avoid that." + "\n";

        public const string RateTip =
            "How common faults are. Every chance is multiplied by this, up to 100%. 1.0 is our "
            + "best estimate of the historical rate." + "\n"
            + "Some errors are in every torpedo, such as running a little deeper than set. Below "
            + "1.0 they get smaller too; above 1.0 they stay as they are." + "\n"
            + "The periods when the magnetic pistol is banned don't change." + "\n" + LaunchNote;

        /// <summary>The five fault groups, in the window's order.</summary>
        public static readonly TorpedoGroup[] Groups =
        {
            Group("Course", "circular runs, turning back, veering off, homing failures",
                "Torpedoes that circle, turn back or veer off, and homing torpedoes that steer "
                + "wrongly." + "\n" + ReturnsTip,
                delegate(PatchState s) { return s.TorpedoCourse; },
                delegate(PatchState s, bool on) { s.TorpedoCourse = on; }),
            Group("Depth", "depth errors, deep and surface runners, erratic runs",
                "Torpedoes that run deeper than set, run on the surface, or don't hold their depth "
                + "or course." + "\n",
                delegate(PatchState s) { return s.TorpedoDepth; },
                delegate(PatchState s, bool on) { s.TorpedoDepth = on; }),
            Group("Pistol", "Duds, early and late explosions, magnetic ban",
                "Torpedoes that hit without exploding, or explode too early or too late. Also the "
                + "periods when the magnetic pistol was banned and works on contact only." + "\n",
                delegate(PatchState s) { return s.TorpedoPistol; },
                delegate(PatchState s, bool on) { s.TorpedoPistol = on; }),
            Group("Pattern", "FAT and LUT",
                "FAT and LUT torpedoes that go wrong in their pattern." + "\n" + ReturnsTip,
                delegate(PatchState s) { return s.TorpedoPattern; },
                delegate(PatchState s, bool on) { s.TorpedoPattern = on; }),
            Group("Propulsion and launch", "dead torpedoes, tube failures",
                "Torpedoes that don't leave the tube, or whose motor fails." + "\n",
                delegate(PatchState s) { return s.TorpedoPropulsion; },
                delegate(PatchState s, bool on) { s.TorpedoPropulsion = on; }),
        };

        static TorpedoGroup Group(string name, string kinds, string tip,
            Func<PatchState, bool> on, Action<PatchState, bool> set)
        {
            TorpedoGroup g = new TorpedoGroup();
            g.Name = name;
            g.Kinds = kinds;
            g.Tip = tip + LaunchNote;
            g.On = on;
            g.Set = set;
            return g;
        }

        /// <summary>Writes the desired settings into the struct in `image`. Throws
        /// if the marker doesn't check out.</summary>
        public static void Write(byte[] image, ApeActStruct s, PatchState d)
        {
            ApeAct.Require(image, s);
            ApeAct.Put(image, s, "multiplier", d.TorpedoRate);
            ApeAct.PutFlag(image, s, "course", d.TorpedoCourse);
            ApeAct.PutFlag(image, s, "depth", d.TorpedoDepth);
            ApeAct.PutFlag(image, s, "pistol", d.TorpedoPistol);
            ApeAct.PutFlag(image, s, "pattern", d.TorpedoPattern);
            ApeAct.PutFlag(image, s, "propulsion", d.TorpedoPropulsion);
        }

        /// <summary>Reads the struct back. False, leaving the model alone, if it
        /// can't be found, as in an ape.act from before this feature.</summary>
        public static bool Read(byte[] image, ApeActStruct s, PatchState into)
        {
            int at = ApeAct.Locate(image, s);
            if (at < 0) return false;
            into.TorpedoRate = Math.Round(ApeAct.Get(image, at, s, "multiplier"), 2);
            into.TorpedoCourse = ApeAct.GetFlag(image, at, s, "course");
            into.TorpedoDepth = ApeAct.GetFlag(image, at, s, "depth");
            into.TorpedoPistol = ApeAct.GetFlag(image, at, s, "pistol");
            into.TorpedoPattern = ApeAct.GetFlag(image, at, s, "pattern");
            into.TorpedoPropulsion = ApeAct.GetFlag(image, at, s, "propulsion");
            return true;
        }
    }

    /// <summary>The file itself: its template, its marked structs, and which
    /// features are on in it.</summary>
    public static class ApeAct
    {
        public const string FileName = "ape.act";
        public const string TemplateResource = "ape.act";

        // No sh3.exe change is needed to load ape.act: stock sh3.exe LoadLibrary's
        // every *.act in the game folder at startup (ADR-0002's 2026-11-25 note).

        /// <summary>The ape.act the patcher was built with, or null if it was
        /// built without one (then no runtime feature is available).</summary>
        public static byte[] EmbeddedTemplate()
        {
            Assembly asm = Assembly.GetExecutingAssembly();
            using (Stream s = asm.GetManifestResourceStream(TemplateResource))
            {
                if (s == null) return null;
                byte[] b = new byte[s.Length];
                int at = 0;
                while (at < b.Length)
                {
                    int n = s.Read(b, at, b.Length - at);
                    if (n <= 0) break;
                    at += n;
                }
                return b;
            }
        }

        /// <summary>The ape.act to deploy for the desired state: a copy of the
        /// template with the feature flags and the values of each feature that is
        /// on. A feature that is off keeps the template's defaults. Throws if a
        /// struct's marker doesn't check out.</summary>
        public static byte[] Build(byte[] template, Manifest m, PatchState d)
        {
            byte[] image = (byte[])template.Clone();
            Require(image, m.FeatureFlagsStruct);
            PutFlag(image, m.FeatureFlagsStruct, "depth_stress", d.DepthApplied);
            PutFlag(image, m.FeatureFlagsStruct, "torpedo_faults", d.TorpedoFaultsApplied);
            if (d.DepthApplied)
            {
                DepthStress.Write(image, m.DepthStressStruct, d);
                DepthStress.WriteExtras(image, m.DepthExtrasStruct, d);
            }
            if (d.TorpedoFaultsApplied) TorpedoFaults.Write(image, m.TorpedoFaultsStruct, d);
            if (d.HydrophonesApplied) Hydrophones.Write(image, m.HydrophonesStruct, d);
            return image;
        }

        /// <summary>Reads which features are on in a deployed ape.act; null when
        /// there is none, and then none is. An ape.act without readable flags is
        /// one from v1.15 or earlier, which had depth stress only. Real hydrophones'
        /// switch isn't a flag here but in its own struct (Hydrophones.Read), so that
        /// this one stays as v1.16 has it.</summary>
        public static void ReadFlags(byte[] image, ApeActStruct s, PatchState into)
        {
            int at = Locate(image, s);
            into.DepthApplied = image != null && (at < 0 || GetFlag(image, at, s, "depth_stress"));
            into.TorpedoFaultsApplied = at >= 0 && GetFlag(image, at, s, "torpedo_faults");
        }

        /// <summary>Null when the struct's marker and version are where the
        /// manifest says, in this image; otherwise why not.</summary>
        public static string Check(byte[] image, ApeActStruct s)
        {
            if (s == null) return "the manifest lacks one of ape.act's structs";
            if (image == null) return "there is no ape.act template";
            if (s.Offset < 0 || s.Offset + s.Size > image.Length)
                return "the struct's offset falls outside ape.act";
            for (int i = 0; i < s.Magic.Length; i++)
                if (image[s.Offset + i] != s.Magic[i])
                    return "ape.act does not hold the " + s.Id + " marker at the manifest's offset";
            if (BitConverter.ToUInt32(image, s.Offset + s.Magic.Length) != s.Version)
                return "ape.act's " + s.Id + " struct is not version " + Fmt.Int((int)s.Version);
            return null;
        }

        /// <summary>Throws when the struct isn't where the manifest says.</summary>
        public static void Require(byte[] image, ApeActStruct s)
        {
            string problem = Check(image, s);
            if (problem != null) throw new PatchException(problem);
        }

        /// <summary>Where the struct starts in `image`: the manifest's offset when
        /// the marker and version are there, else the one place in the file where
        /// the marker is followed by this version. -1 when there is no such place,
        /// or more than one.
        ///
        /// An ape.act deployed by an older APE has the struct wherever that
        /// build's linker put it, and a rebuild moves it (1.14 -> 1.15: 38920 ->
        /// 152072). Same version means same fields, so the player's values still
        /// read back, and the next apply rewrites the file from this template.
        /// The bare marker also sits outside .data, but not followed by a version.</summary>
        public static int Locate(byte[] image, ApeActStruct s)
        {
            if (Check(image, s) == null) return s.Offset;
            if (s == null || image == null) return -1;
            int found = -1;
            for (int at = 0; at + s.Size <= image.Length; at++)
            {
                if (!HoldsHeader(image, at, s)) continue;
                if (found >= 0) return -1;
                found = at;
            }
            return found;
        }

        static bool HoldsHeader(byte[] image, int at, ApeActStruct s)
        {
            for (int i = 0; i < s.Magic.Length; i++)
                if (image[at + i] != s.Magic[i]) return false;
            return BitConverter.ToUInt32(image, at + s.Magic.Length) == s.Version;
        }

        public static void Put(byte[] image, ApeActStruct s, string field, double value)
        {
            BitConverter.GetBytes((float)value).CopyTo(image, s.Offset + s.FieldAt(field));
        }

        public static double Get(byte[] image, int at, ApeActStruct s, string field)
        {
            return BitConverter.ToSingle(image, at + s.FieldAt(field));
        }

        public static void PutFlag(byte[] image, ApeActStruct s, string field, bool on)
        {
            BitConverter.GetBytes(on ? 1u : 0u).CopyTo(image, s.Offset + s.FieldAt(field));
        }

        public static bool GetFlag(byte[] image, int at, ApeActStruct s, string field)
        {
            return BitConverter.ToUInt32(image, at + s.FieldAt(field)) != 0;
        }
    }
}
