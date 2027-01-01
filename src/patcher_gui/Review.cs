// "What will change", in game terms.
//
// The review list is the tool's central claim to the player: it says what their
// settings will do, not what bytes will move.  So it names no file, no address
// and no ValN key -- a decision taken in the prototype round and kept here --
// and it is grouped by feature, because a feature is what a checkbox owns.
// The one exception is the crush-time patch, which names every .zon it writes:
// its targets are discovered per install, and the player has to see which
// classes they are (depth-pressure-stress ticket 16).
//
// It lives in the core rather than the form for the same reason the arithmetic
// does: it is the part worth testing, and the WinForms layer only lays it out.

using System;
using System.Collections.Generic;

namespace ApePatcher
{
    public class ReviewLine
    {
        public string Text;
        public bool Warn;

        public ReviewLine(string text, bool warn) { Text = text; Warn = warn; }
    }

    public class ReviewGroup
    {
        public string Title;
        public List<ReviewLine> Lines = new List<ReviewLine>();
    }

    public class Review
    {
        public List<ReviewGroup> Groups = new List<ReviewGroup>();

        /// <summary>How many features will change. Zero is the case the panel has
        /// to state outright, so an empty list is never ambiguous.</summary>
        public int FeatureCount;

        /// <summary>Shown instead of the groups when nothing will change.</summary>
        public string NothingText;

        public bool NothingIsWarning;

        /// <summary>Shown under the groups when something will.</summary>
        public string Footnote =
            "Nothing else is touched, including your other hsieOptions choices.";

        public bool Empty { get { return Groups.Count == 0; } }

        // h.sie's own hull roll, stated in the words the player sees.
        const string HsieHullRoll = "5 to 20%";

        public static Review Build(InstallReport install, WritePlan plan, PatchState desired)
        {
            Review r = new Review();

            if (!install.Supported)
            {
                r.NothingText = "Nothing — APE could not read this install.";
                r.NothingIsWarning = true;
                return r;
            }

            if (plan.Touches(Manifest.HullPatchId)) r.Groups.Add(Hull(desired));
            if (plan.Touches(Manifest.DieselPatchId)) r.Groups.Add(Diesel(plan, desired));
            if (plan.Touches(CrushTime.PatchId)) r.Groups.Add(Crush(install, plan, desired));
            if (plan.Touches(MotorZoneFix.PatchId)) r.Groups.Add(MotorZone(desired));
            if (plan.Touches(DepthStress.PatchId)) r.Groups.Add(Depth(plan, desired));
            if (plan.Touches(TorpedoFaults.PatchId)) r.Groups.Add(Torpedoes(plan, desired));
            if (plan.Touches(Hydrophones.PatchId)) r.Groups.Add(Hydrophones.Review(install, plan, desired));
            if (plan.Touches(Manifest.ContactPromptPatchId)) r.Groups.Add(ContactPrompt(desired));
            r.FeatureCount = r.Groups.Count;

            if (r.Groups.Count == 0)
                r.NothingText = "Nothing. Every feature is left exactly as this install "
                    + "already has it.";
            return r;
        }

        /// <summary>The panel's own description of the option, shared with the
        /// review so both say the same thing.</summary>
        public const string ContactPromptText = "The game no longer asks what to do when a warship, "
            + "merchant, submarine or aircraft is sighted. The boat keeps its current orders, even if "
            + "you saved another default action. Crew still reports normally.";

        static ReviewGroup ContactPrompt(PatchState d)
        {
            ReviewGroup g = new ReviewGroup();
            g.Title = "No contact prompt";
            g.Lines.Add(new ReviewLine(d.NoContactPromptApplied
                ? ContactPromptText
                : "The game asks again when a unit is sighted, or carries out the default action you "
                    + "saved for that type of unit.", false));
            g.Lines.Add(new ReviewLine("Takes effect the next time you start SH3.", false));
            return g;
        }

        /// <summary>The starboard motor zone fix (ticket 33), in what the player
        /// sees on the damage screen.</summary>
        static ReviewGroup MotorZone(PatchState d)
        {
            ReviewGroup g = new ReviewGroup();
            g.Title = MotorZoneFix.PatchName;
            if (d.MotorZoneFixApplied)
            {
                g.Lines.Add(new ReviewLine("The starboard electric motor moves back into the electric "
                    + "engine room: its damage shows there, and a repair team sent there repairs it.", false));
                g.Lines.Add(new ReviewLine("Hits in the bow quarters no longer damage it.", false));
            }
            else
            {
                g.Lines.Add(new ReviewLine("The starboard electric motor goes back to the bow quarters, "
                    + "as this install shipped: its damage shows there, and only a repair team sent "
                    + "there repairs it.", false));
            }
            g.Lines.Add(new ReviewLine("Takes effect the next time you start SH3.", false));
            return g;
        }

        /// <summary>Why a class the crush-time patch will not touch is left alone,
        /// or null for one it can write. Shared with the panel's own note.</summary>
        public static string LeftAlone(UBoatZon b)
        {
            if (b.State == ZonState.ChangedByOtherMod)
                return b.FileName + " was changed by another mod after APE wrote it. APE leaves "
                    + "it alone.";
            if (b.State == ZonState.Unreadable)
                return "APE cannot read " + b.FileName + " safely (" + b.Problem + "). APE "
                    + "leaves it alone.";
            return null;
        }

        /// <summary>The one group that names files: the player has to be able to
        /// see which classes, and which shared AI boats, a crush time reaches
        /// (ticket 16).</summary>
        static ReviewGroup Crush(InstallReport install, WritePlan plan, PatchState d)
        {
            ReviewGroup g = new ReviewGroup();
            g.Title = CrushTime.PatchName;

            if (!d.CrushApplied)
            {
                g.Lines.Add(new ReviewLine("Each U-boat's own crush speed comes back, from the "
                    + "copy APE kept beside its .zon file.", false));
                foreach (ZonWrite w in plan.ZonWrites)
                    g.Lines.Add(new ReviewLine("Restores " + w.Boat.RelativePath + ".", false));
            }
            else
            {
                g.Lines.Add(new ReviewLine("Below crush depth, a U-boat at full hull is crushed in "
                    + "roughly " + Fmt.Int(d.CrushTime) + (d.CrushTime == 1 ? " second" : " seconds")
                    + ", whatever its class: a little longer just past crush depth, about a third "
                    + "as long at its rated crush depth.", false));
                foreach (ZonWrite w in plan.ZonWrites)
                    g.Lines.Add(new ReviewLine("Writes " + w.Boat.RelativePath + ": "
                        + Fmt.F1(w.Boat.Record.HitPoints) + " hull ÷ " + Fmt.Int(d.CrushTime)
                        + " s = " + Fmt.F2(w.CrashSpeed) + " hull per second.", false));
                g.Lines.Add(new ReviewLine("AI U-boats of these classes change too, because they "
                    + "share the file.", false));
            }

            foreach (UBoatZon b in install.UBoats)
            {
                string why = LeftAlone(b);
                if (why != null) g.Lines.Add(new ReviewLine(why, true));
            }
            g.Lines.Add(new ReviewLine("The game reads this when a mission loads, so it takes "
                + "effect from the next mission you start or load.", false));
            return g;
        }

        /// <summary>Depth stress, in game terms: where the tiers begin and what each
        /// does. An effect at its neutral value is said to be off (ticket 23).</summary>
        static ReviewGroup Depth(WritePlan plan, PatchState d)
        {
            ReviewGroup g = new ReviewGroup();
            g.Title = DepthStress.PatchName;

            if (!d.DepthApplied)
            {
                g.Lines.Add(new ReviewLine("Depth stress is taken out. Deep water costs a boat "
                    + "nothing until it reaches crush depth, as stock has it.", false));
                if (plan.SilentFix != null)
                    g.Lines.Add(new ReviewLine("Stiebler's Silent Running Fix, which APE had switched "
                        + "off, is switched on again.", false));
                g.Lines.Add(new ReviewLine(DepthStress.LaunchNote, false));
                return g;
            }

            if (plan.ApeAct != null && plan.ApeAct.Refusal != null)
                g.Lines.Add(new ReviewLine("APE cannot set depth stress up from this build, so Apply will refuse.", true));

            string t2 = Fmt.Int((int)Math.Round(d.Tier2Depth)) + " m";
            g.Lines.Add(new ReviewLine("Above 100 m nothing changes. Tier 1 runs from 100 m to "
                + t2 + ", and tier 2 from " + t2 + " down.", false));
            g.Lines.Add(new ReviewLine("Tier 1: " + Tier(d.HullMult1, d.Leakage1), false));
            g.Lines.Add(new ReviewLine("Tier 2: " + Tier(d.HullMult2, d.Leakage2), false));
            g.Lines.Add(new ReviewLine("Below crush depth (tier 3) all of it carries on at tier 2's "
                + "values. A class whose crush depth is shallower than " + t2 + " goes straight "
                + "from tier 1 to tier 3.", false));
            g.Lines.Add(new ReviewLine("Crush damage itself is never multiplied. Coming up above "
                + "100 m stops the leakage; water already in the boat stays until the crew "
                + "pumps it.", false));

            if (d.Leakage1 > 0 || d.Leakage2 > 0)
                g.Lines.Add(new ReviewLine("Leakage fills the electric engine room, and never past "
                    + "80% full. The electric engine room must be crewed for its water to be "
                    + "pumped.", false));
            if (plan.SilentFix != null)
                g.Lines.Add(new ReviewLine("Stiebler's Silent Running Fix is switched off: depth stress "
                    + "replaces it, and with both on the boat would sink faster in silent "
                    + "running. It comes back when you take depth stress out.", false));
            g.Lines.Add(new ReviewLine(Motor(d), false));
            if (d.MotorDamage > 0)
                g.Lines.Add(new ReviewLine("At " + Fmt.F1(DepthStress.WarningLevel(d)) + "% the chief "
                    + "engineer warns you once: \u201c" + MotorMessage(d) + "\u201d", false));
            if (d.MotorDamage > 0)
                g.Lines.Add(new ReviewLine("Ordering stop protects the motors. Motor damage never "
                    + "takes a motor past 90%, so the crew can always repair it.", false));
            if (NeutralTier(d.HullMult1, d.Leakage1) && NeutralTier(d.HullMult2, d.Leakage2)
                && d.MotorDamage <= 0)
                g.Lines.Add(new ReviewLine("Every effect is at its neutral value, so depth stress "
                    + "will do nothing.", true));
            g.Lines.Add(new ReviewLine(DepthStress.LaunchNote, false));
            return g;
        }

        static string MotorMessage(PatchState d)
        {
            string text = d.MotorMessage.Trim();
            return text.Length == 0 ? DepthStress.DefaultMessage : text;
        }

        static bool NeutralTier(double mult, double leak)
        {
            return mult <= 1.0 && leak <= 0;
        }

        /// <summary>Motor flooding damage (ticket 31, ADR-0012): one threshold
        /// and one amount, at any depth, not per tier.</summary>
        static string Motor(PatchState d)
        {
            if (d.MotorDamage <= 0) return "Motor damage off (0).";
            return "Motor damage, at any depth: while the electric engine room is at least "
                + Fmt.F1(d.FloodThreshold) + "% flooded and the motors are ordered to run "
                + "(ahead or astern), each electric motor loses " + Fmt.F1(d.MotorDamage)
                + "% of its health per game-second.";
        }

        static string Tier(double mult, double leak)
        {
            string hull = mult > 1.0
                ? "hull damage is multiplied by " + Fmt.F2(mult)
                : "hull multiplier off (1.0)";
            string seep = leak > 0
                ? "water seeps in at " + Fmt.F1To2(leak) + "% of the electric engine room per game-minute"
                : "leakage off (0)";
            return hull + "; " + seep + ".";
        }

        static ReviewGroup Torpedoes(WritePlan plan, PatchState d)
        {
            ReviewGroup g = new ReviewGroup();
            g.Title = TorpedoFaults.PatchName;

            if (!d.TorpedoFaultsApplied)
            {
                g.Lines.Add(new ReviewLine("Torpedo faults are taken out. The game's own torpedo "
                    + "failures and h.sie's come back.", false));
                g.Lines.Add(new ReviewLine(TorpedoFaults.LaunchNote, false));
                return g;
            }

            if (plan.ApeAct != null && plan.ApeAct.Refusal != null)
                g.Lines.Add(new ReviewLine("APE cannot set torpedo faults up from this build, so Apply will refuse.", true));

            List<string> off = new List<string>();
            foreach (TorpedoGroup group in TorpedoFaults.Groups)
                if (!group.On(d)) off.Add(group.Name);

            if (off.Count == TorpedoFaults.Groups.Length)
            {
                g.Lines.Add(new ReviewLine("No torpedo will fail.", false));
                g.Lines.Add(new ReviewLine("The game's own torpedo failures and h.sie's are switched "
                    + "off, for your own torpedoes in single player, and every group of APE's is "
                    + "off too.", false));
                g.Lines.Add(new ReviewLine(TorpedoFaults.LaunchNote, false));
                return g;
            }

            g.Lines.Add(new ReviewLine("The game's own torpedo failures and h.sie's are replaced by "
                + "APE's, for your own torpedoes in single player.", false));
            foreach (TorpedoGroup group in TorpedoFaults.Groups)
                if (group.On(d))
                    g.Lines.Add(new ReviewLine(group.Name + ": " + group.Kinds + ".", false));
            if (off.Count > 0)
                g.Lines.Add(new ReviewLine("Switched off: " + string.Join(", ", off.ToArray()) + ".", false));
            if (d.TorpedoRate != 1.0)
                g.Lines.Add(new ReviewLine("Fault rate × " + Fmt.F1To2(d.TorpedoRate) + ": every chance is "
                    + "multiplied by that, up to 100%."
                    + (d.TorpedoRate < 1.0 && (d.TorpedoDepth || d.TorpedoPattern)
                        ? " The errors every torpedo has get smaller too." : ""), false));
            if (d.TorpedoCourse || d.TorpedoPattern)
                g.Lines.Add(new ReviewLine("A faulty torpedo can hit and sink your own boat. Move or "
                    + "dive after firing, or switch off both Course and Pattern.", true));
            g.Lines.Add(new ReviewLine(TorpedoFaults.DudOptionNote, false));
            g.Lines.Add(new ReviewLine(TorpedoFaults.LaunchNote, false));
            return g;
        }

        /// <summary>The derived-stats block under the diesel fields. Threshold
        /// first; the percentage appears only when it is non-zero, and only with
        /// its conditions named, because 3.1% is conditional on two hits landing
        /// on the same engine with the first still unrepaired -- it is not a
        /// per-patrol risk figure.</summary>
        public static List<ReviewLine> DieselStats(PatchState d)
        {
            List<ReviewLine> lines = new List<ReviewLine>();
            lines.Add(new ReviewLine("Mean damage per event   " + Fmt.F2(d.MeanDamage)
                + " of the engine", false));
            if (d.OneHitNeverDestroys)
                lines.Add(new ReviewLine("One hit never destroys an engine.", false));
            if (!d.TwoHitsCanDestroy)
                lines.Add(new ReviewLine("Two hits cannot destroy one either.", false));
            else
            {
                lines.Add(new ReviewLine("Two hits on the same engine, the first", true));
                lines.Add(new ReviewLine("still unrepaired, destroy it "
                    + Fmt.F1(d.PercentTwoHitsDestroy) + "% of the time.", true));
            }
            lines.Add(new ReviewLine("Wear rate               " + Fmt.Sci(d.Pdso)
                + " per game-second", false));
            return lines;
        }

        static ReviewGroup Hull(PatchState d)
        {
            ReviewGroup g = new ReviewGroup();
            g.Title = "Hull repair at sea";

            if (!d.HullApplied)
            {
                g.Lines.Add(new ReviewLine("h.sie's own " + HsieHullRoll + " repair roll comes "
                    + "back. APE's change is taken out.", false));
                return g;
            }

            if (d.HullRepairsNothing)
            {
                g.Lines.Add(new ReviewLine("The crew will repair nothing at sea. APE stays "
                    + "applied — unchecking the feature instead gives h.sie's "
                    + HsieHullRoll + " roll back.", true));
                return g;
            }

            g.Lines.Add(new ReviewLine("The crew repairs " + Fmt.Int(d.HullMin) + " to "
                + Fmt.Int(d.HullMax) + "% of maximum hull each time they succeed, instead of "
                + "h.sie's " + HsieHullRoll + ".", false));
            return g;
        }

        static ReviewGroup Diesel(WritePlan plan, PatchState d)
        {
            ReviewGroup g = new ReviewGroup();
            g.Title = "Diesel damage";

            if (!d.DieselApplied)
            {
                g.Lines.Add(new ReviewLine("h.sie's own damage model comes back — his rate, "
                    + "his two damage bands, and his flank-only speed curve.", false));
                return g;
            }

            g.Lines.Add(new ReviewLine("A diesel takes damage about " + Fmt.F1(d.Rate)
                + " times per 10,000 hours of running, at any speed.", false));
            g.Lines.Add(new ReviewLine("Each hit costs " + Fmt.F2(d.BandLo) + " to "
                + Fmt.F2(d.BandHi) + " of one engine.", false));

            // Lead with the threshold, because it is the fact that decides the
            // outcome; show the percentage only when it is non-zero, and only
            // with its conditions named.
            if (d.OneHitNeverDestroys)
                g.Lines.Add(new ReviewLine("One hit never destroys an engine, so the crew can "
                    + "always repair it.", false));
            if (!d.TwoHitsCanDestroy)
                g.Lines.Add(new ReviewLine("Two hits cannot destroy one either.", false));
            else
                g.Lines.Add(new ReviewLine("Two hits on the same engine, the first still "
                    + "unrepaired, destroy it " + Fmt.F1(d.PercentTwoHitsDestroy)
                    + "% of the time — and a destroyed engine cannot be repaired at sea.",
                    true));

            g.Lines.Add(new ReviewLine("Diesels below one tenth telegraph count as idle and "
                + "take no wear.", false));

            foreach (PlannedWrite w in plan.Writes)
                if (w.Site.Store == SiteStore.MenuText)
                {
                    string text = d.DieselMessage.Trim();
                    g.Lines.Add(new ReviewLine("The crew reports: \u201c"
                        + (text.Length == 0 ? w.Site.LiteralValue : text) + "\u201d", false));
                }

            if (d.UnderFloat32Epsilon)
                g.Lines.Add(new ReviewLine("That rate is finer than the game could otherwise "
                    + "resolve. It works only because APE replaces h.sie's probability "
                    + "helper.", false));
            return g;
        }
    }
}
