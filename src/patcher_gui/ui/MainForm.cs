// The one window: prototype variant C, folded into the real tool.
//
// An install-verification header across the top, the features down the left,
// a plain-English "what will change" list on the right, and one Apply that
// commits everything at once.
//
// This layer holds no logic.  It binds controls to a PatchState, asks
// PatchSession for a plan and a Review, and renders what they say.  Every number
// it shows comes from the model already formatted; nothing here computes a
// probability, an offset or an encoding.

using System;
using System.Collections.Generic;
using System.Drawing;
using System.Windows.Forms;

namespace ApePatcher.Ui
{
    class MainForm : Form
    {
        PatchSession session;
        PatchState desired;
        bool binding;               // true while controls are being set from the model

        // header
        Panel header;
        Label verdict, verdictSub;
        Label rowPath, rowBuild;

        // hull
        CheckBox hullOn;
        Label hullTitle, hullState, hullNote;
        NumericUpDown hullMin, hullMax;

        // diesel
        CheckBox dieselOn;
        Label dieselTitle, dieselState, dieselState2, dieselNote;
        NumericUpDown rate, bandLo, bandHi;
        TextBox dieselMessage;
        Label rateUnitLabel;
        FlowLayoutPanel statsBox;
        Panel dieselFields;

        // crush time (depth-pressure-stress ticket 16)
        CheckBox crushOn;
        Label crushTitle, crushState, crushNote;
        NumericUpDown crushTime;
        Control crushFields;
        ToolTip tips;

        // depth stress (depth-pressure-stress ticket 23)
        CheckBox depthOn;
        Label depthTitle, depthState, depthNote;
        Control depthFields;
        TextBox motorMessage;
        List<DepthField> depthInputs = new List<DepthField>();

        // torpedo faults (.scratch/torpedo-faults/PRD.md)
        CheckBox torpedoOn;
        Label torpedoTitle, torpedoDudNote, torpedoState, torpedoNote;
        Control torpedoFields;
        CheckBox[] torpedoGroups;   // one per TorpedoFaults.Groups
        NumericUpDown torpedoRate;

        // real hydrophones
        CheckBox hydroOn, hydroChart, hydroNotepad;
        Label hydroTitle, hydroState, hydroNote;
        Control hydroFields;

        // starboard motor zone fix (depth-pressure-stress ticket 33)
        CheckBox zoneOn;
        Label zoneTitle, zoneState;

        // no contact prompt
        CheckBox contactOn;
        Label contactTitle, contactState;

        class DepthField
        {
            public NumericUpDown Box;
            public Func<double> Get;
        }

        // right column
        Label reviewHeading, reviewCount;
        Panel reviewList;

        // commit
        Button apply;
        Label commitNote;

        public MainForm(PatchSession opened)
        {
            session = opened;
            desired = session.Current.Clone();

            Text = "APE Patch Extensions";
            Font = Look.Base;
            Icon = Look.AppIcon();
            AutoScaleMode = AutoScaleMode.Dpi;
            ClientSize = new Size(1010, 760);
            MinimumSize = new Size(900, 640);
            StartPosition = FormStartPosition.CenterScreen;
            BackColor = Look.Page;

            Controls.Add(BuildRightColumn());
            Controls.Add(BuildLeftColumn());
            Controls.Add(BuildHeader());
            Controls.Add(BuildCommitBar());

            SetTabOrder();
            Sync();
        }

        // -- header ------------------------------------------------------------

        Control BuildHeader()
        {
            header = new Panel();
            header.Dock = DockStyle.Top;
            header.Height = 116;
            header.BackColor = Color.White;

            Control art = BuildArt();
            art.Location = new Point(16, 10);
            header.Controls.Add(art);

            BrandLabel brand = new BrandLabel();
            brand.Location = new Point(104, 14);
            brand.ForeColor = SystemColors.ControlText;
            header.Controls.Add(brand);

            verdict = Widgets.Label("", Look.Bold, SystemColors.ControlText);
            verdict.Location = new Point(104, 50);
            header.Controls.Add(verdict);

            verdictSub = Widgets.Label("", Look.Base, Look.Dim);
            verdictSub.Location = new Point(104, 72);
            header.Controls.Add(verdictSub);

            rowPath = MonoRow(0);
            rowBuild = MonoRow(1);
            header.Controls.Add(rowPath);
            header.Controls.Add(rowBuild);
            return header;
        }

        Label MonoRow(int index)
        {
            Label l = new Label();
            l.Font = Look.Mono;
            l.AutoSize = false;
            l.Location = new Point(436, 24 + index * 20);
            l.Size = new Size(540, 18);
            l.AutoEllipsis = true;
            return l;
        }

        Control BuildArt()
        {
            Image img = Look.Art();
            if (img != null)
            {
                PictureBox pb = new PictureBox();
                pb.Image = img;
                pb.SizeMode = PictureBoxSizeMode.Zoom;   // the art is 187x251, portrait
                pb.BackColor = Color.Transparent;
                pb.Size = new Size(72, 96);
                return pb;
            }
            Panel placeholder = new Panel();
            placeholder.Size = new Size(72, 96);
            placeholder.BorderStyle = BorderStyle.FixedSingle;
            placeholder.BackColor = Color.FromArgb(236, 237, 240);
            return placeholder;
        }

        // -- left column: the features -----------------------------------------

        Control BuildLeftColumn()
        {
            FlowLayoutPanel column = new FlowLayoutPanel();
            column.Dock = DockStyle.Left;
            column.Width = 440;
            column.FlowDirection = FlowDirection.TopDown;
            column.WrapContents = false;
            column.AutoScroll = true;
            column.Padding = new Padding(18, 14, 12, 14);
            column.BackColor = Look.Page;

            const int inner = 380;

            // ---- hull repair
            hullOn = new CheckBox();
            hullOn.AutoSize = true;
            hullOn.Text = "";
            hullOn.Margin = new Padding(0, 0, 0, 0);
            hullTitle = Widgets.Label("Hull repair at sea", Look.Bold, SystemColors.ControlText);
            column.Controls.Add(Row(hullOn, hullTitle));
            hullOn.CheckedChanged += delegate { if (!binding) { desired.HullApplied = hullOn.Checked; Sync(); } };

            hullState = Widgets.Wrapped("", Look.Base, Look.Dim, inner);
            hullState.Margin = new Padding(22, 2, 0, 4);
            column.Controls.Add(hullState);

            Site hullFloor = SiteOf(Manifest.HullPatchId, "hull-roll-floor");
            Site hullWidth = SiteOf(Manifest.HullPatchId, "hull-roll-width");
            hullMin = Widgets.Num(desired.HullMin, (decimal)hullFloor.Min, (decimal)hullFloor.Max, 0, 1, 62);
            hullMax = Widgets.Num(desired.HullMax, (decimal)hullWidth.Min, (decimal)hullWidth.Max, 0, 1, 62);
            hullMin.ValueChanged += delegate { if (!binding) { desired.HullMin = (int)hullMin.Value; Sync(); } };
            hullMax.ValueChanged += delegate { if (!binding) { desired.HullMax = (int)hullMax.Value; Sync(); } };
            column.Controls.Add(Fields(new Control[] {
                hullMin,
                Widgets.Label("to", Look.Base, Look.Dim),
                hullMax,
                Widgets.Label("% of maximum hull per event", Look.Base, Look.Dim) }));

            hullNote = Widgets.Wrapped("", Look.Base, Look.Warn, inner);
            hullNote.Margin = new Padding(22, 2, 0, 12);
            column.Controls.Add(hullNote);

            // ---- diesel damage
            dieselOn = new CheckBox();
            dieselOn.AutoSize = true;
            dieselOn.Text = "";
            dieselTitle = Widgets.Label("Diesel damage", Look.Bold, SystemColors.ControlText);
            column.Controls.Add(Row(dieselOn, dieselTitle));
            dieselOn.CheckedChanged += delegate { if (!binding) { desired.DieselApplied = dieselOn.Checked; Sync(); } };

            dieselState = Widgets.Wrapped("", Look.Base, Look.Dim, inner);
            dieselState.Margin = new Padding(22, 2, 0, 0);
            column.Controls.Add(dieselState);

            dieselState2 = Widgets.Wrapped("", Look.Base, Look.Dim, inner);
            dieselState2.Margin = new Padding(22, 0, 0, 4);
            column.Controls.Add(dieselState2);

            rate = Widgets.RateSpinner((decimal)desired.Rate, 0.1m, (decimal)PatchState.RateCeiling, 72);
            rate.ValueChanged += delegate { if (!binding) { desired.Rate = (double)rate.Value; Sync(); } };
            bandLo = Widgets.Num((decimal)desired.BandLo, 0.01m, 0.99m, 2, 0.01m, 64);
            bandHi = Widgets.Num((decimal)desired.BandHi, 0.01m, 0.99m, 2, 0.01m, 64);
            bandLo.ValueChanged += delegate { if (!binding) { desired.BandLo = (double)bandLo.Value; Sync(); } };
            bandHi.ValueChanged += delegate { if (!binding) { desired.BandHi = (double)bandHi.Value; Sync(); } };

            dieselFields = new Panel();
            dieselFields.AutoSize = true;
            dieselFields.AutoSizeMode = AutoSizeMode.GrowAndShrink;
            dieselFields.Margin = new Padding(0, 0, 0, 0);
            FlowLayoutPanel stack = new FlowLayoutPanel();
            stack.FlowDirection = FlowDirection.TopDown;
            stack.WrapContents = false;
            stack.AutoSize = true;
            stack.AutoSizeMode = AutoSizeMode.GrowAndShrink;
            rateUnitLabel = Widgets.Label("events per 10,000 hours of running", Look.Base, Look.Dim);
            stack.Controls.Add(Fields(new Control[] { rate, rateUnitLabel }));
            stack.Controls.Add(Fields(new Control[] {
                bandLo,
                Widgets.Label("to", Look.Base, Look.Dim),
                bandHi,
                Widgets.Label("of one engine per event", Look.Base, Look.Dim) }));
            // The diesel report (gui-patcher ticket 16). No MaxLength: a longer text
            // already in the file has to show whole.
            dieselMessage = new TextBox();
            dieselMessage.Width = inner - 30;
            dieselMessage.TextChanged += delegate { if (!binding) { desired.DieselMessage = dieselMessage.Text; Sync(); } };
            stack.Controls.Add(Fields(new Control[] {
                Widgets.Label("Message in the game (leave empty for APE's own)", Look.Base, Look.Dim) }));
            Control messageRow = Fields(new Control[] { dieselMessage });
            dieselMessage.Margin = new Padding(0);
            stack.Controls.Add(messageRow);
            dieselFields.Controls.Add(stack);
            column.Controls.Add(dieselFields);

            dieselNote = Widgets.Wrapped("", Look.Base, Look.Warn, inner);
            dieselNote.Margin = new Padding(22, 2, 0, 4);
            column.Controls.Add(dieselNote);

            statsBox = new FlowLayoutPanel();
            statsBox.FlowDirection = FlowDirection.TopDown;
            statsBox.WrapContents = false;
            statsBox.AutoSize = true;
            statsBox.AutoSizeMode = AutoSizeMode.GrowAndShrink;
            statsBox.Margin = new Padding(22, 4, 0, 4);
            column.Controls.Add(statsBox);

            // ---- crush time
            crushOn = new CheckBox();
            crushOn.AutoSize = true;
            crushOn.Text = "";
            crushTitle = Widgets.Label(CrushTime.PatchName, Look.Bold, SystemColors.ControlText);
            column.Controls.Add(Row(crushOn, crushTitle));
            crushOn.CheckedChanged += delegate { if (!binding) { desired.CrushApplied = crushOn.Checked; Sync(); } };

            crushState = Widgets.Wrapped("", Look.Base, Look.Dim, inner);
            crushState.Margin = new Padding(22, 2, 0, 4);
            column.Controls.Add(crushState);

            crushTime = Widgets.Num(desired.CrushTime, PatchState.CrushTimeMin,
                PatchState.CrushTimeMax, 0, 1, 72);
            crushTime.ValueChanged += delegate { if (!binding) { desired.CrushTime = (int)crushTime.Value; Sync(); } };
            Label crushLabel = Widgets.Label("Crush time (seconds)", Look.Base, Look.Dim);
            crushFields = Fields(new Control[] { crushLabel, crushTime });
            column.Controls.Add(crushFields);

            tips = new ToolTip();
            string tip = "Roughly how long a U-boat at full hull lasts below crush depth, on the "
                + "same scale for every class." + Environment.NewLine
                + "Crush damage grows the deeper the boat goes and the weaker its hull gets: just "
                + "past crush depth a boat lasts a little longer than this, at its rated crush "
                + "depth about a third as long." + Environment.NewLine
                + "Crush depth begins at 70% of the rated crush depth at full hull, and gets "
                + "shallower as the hull is damaged." + Environment.NewLine
                + "APE writes each class's crush speed as its hull hit points divided by this time."
                + Environment.NewLine
                + "The game reads it when a mission loads, so a change takes effect from the next "
                + "mission you start or load.";
            tips.SetToolTip(crushTime, tip);
            tips.SetToolTip(crushLabel, tip);

            crushNote = Widgets.Wrapped("", Look.Base, Look.Warn, inner);
            crushNote.Margin = new Padding(22, 2, 0, 12);
            column.Controls.Add(crushNote);

            // ---- depth stress
            depthOn = new CheckBox();
            depthOn.AutoSize = true;
            depthOn.Text = "";
            depthTitle = Widgets.Label(DepthStress.PatchName, Look.Bold, SystemColors.ControlText);
            column.Controls.Add(Row(depthOn, depthTitle));
            depthOn.CheckedChanged += delegate { if (!binding) { desired.DepthApplied = depthOn.Checked; Sync(); } };

            depthState = Widgets.Wrapped("", Look.Base, Look.Dim, inner);
            depthState.Margin = new Padding(22, 2, 0, 4);
            column.Controls.Add(depthState);

            FlowLayoutPanel depthStack = new FlowLayoutPanel();
            depthStack.FlowDirection = FlowDirection.TopDown;
            depthStack.WrapContents = false;
            depthStack.AutoSize = true;
            depthStack.AutoSizeMode = AutoSizeMode.GrowAndShrink;
            depthStack.Margin = new Padding(0, 0, 0, 0);
            depthFields = depthStack;
            column.Controls.Add(depthStack);

            AddDepth(depthStack, "Tier-2 depth", "m", PatchState.Tier2DepthMin, PatchState.Tier2DepthMax,
                0, 1, DepthStress.Tier2DepthTip, delegate { return desired.Tier2Depth; },
                delegate(double v) { desired.Tier2Depth = v; });
            depthStack.Controls.Add(Widgets.Label("Tier 1 — from 100 m", Look.Bold, Look.Dim));
            AddDepth(depthStack, "Leakage", "% per game-minute", PatchState.LeakageMin, PatchState.LeakageMax,
                2, 0.05m, DepthStress.LeakageTip, delegate { return desired.Leakage1; },
                delegate(double v) { desired.Leakage1 = v; });
            AddDepth(depthStack, "Hull multiplier", "×", (decimal)PatchState.HullMultMin,
                (decimal)PatchState.HullMultMax, 2, 0.05m, DepthStress.HullMultTip,
                delegate { return desired.HullMult1; }, delegate(double v) { desired.HullMult1 = v; });
            depthStack.Controls.Add(Widgets.Label("Tier 2 — from the tier-2 depth", Look.Bold, Look.Dim));
            AddDepth(depthStack, "Leakage", "% per game-minute", PatchState.LeakageMin, PatchState.LeakageMax,
                2, 0.05m, DepthStress.LeakageTip, delegate { return desired.Leakage2; },
                delegate(double v) { desired.Leakage2 = v; });
            AddDepth(depthStack, "Hull multiplier", "×", (decimal)PatchState.HullMultMin,
                (decimal)PatchState.HullMultMax, 2, 0.05m, DepthStress.HullMultTip,
                delegate { return desired.HullMult2; }, delegate(double v) { desired.HullMult2 = v; });
            depthStack.Controls.Add(Widgets.Label("Motor flooding — at any depth", Look.Bold, Look.Dim));
            AddDepth(depthStack, "Flooding threshold", "% flood", PatchState.FloodThresholdMin,
                PatchState.FloodThresholdMax, 0, 5, DepthStress.FloodThresholdTip,
                delegate { return desired.FloodThreshold; }, delegate(double v) { desired.FloodThreshold = v; });
            AddDepth(depthStack, "Motor damage", "% per game-second", PatchState.MotorDamageMin,
                PatchState.MotorDamageMax, 1, 0.5m, DepthStress.MotorDamageTip,
                delegate { return desired.MotorDamage; }, delegate(double v) { desired.MotorDamage = v; });

            // The flooding warning (ticket 37), by the diesel report's rules.
            motorMessage = new TextBox();
            motorMessage.Width = inner - 30;
            motorMessage.TextChanged += delegate { if (!binding) { desired.MotorMessage = motorMessage.Text; Sync(); } };
            Label motorMessageLabel = Widgets.Label(DepthStress.MessageLabel, Look.Base, Look.Dim);
            tips.SetToolTip(motorMessage, DepthStress.MessageTip);
            tips.SetToolTip(motorMessageLabel, DepthStress.MessageTip);
            depthStack.Controls.Add(Fields(new Control[] { motorMessageLabel }));
            depthStack.Controls.Add(Fields(new Control[] { motorMessage }));
            motorMessage.Margin = new Padding(0);

            depthNote = Widgets.Wrapped("", Look.Base, Look.Warn, inner);
            depthNote.Margin = new Padding(22, 2, 0, 12);
            column.Controls.Add(depthNote);

            // ---- torpedo faults
            torpedoOn = new CheckBox();
            torpedoOn.AutoSize = true;
            torpedoOn.Text = "";
            torpedoTitle = Widgets.Label(TorpedoFaults.PatchName, Look.Bold, SystemColors.ControlText);
            column.Controls.Add(Row(torpedoOn, torpedoTitle));
            torpedoOn.CheckedChanged += delegate { if (!binding) { desired.TorpedoFaultsApplied = torpedoOn.Checked; Sync(); } };

            torpedoDudNote = Widgets.Wrapped(TorpedoFaults.DudOptionNote, Look.Base, Look.Warn, inner);
            torpedoDudNote.Margin = new Padding(22, 2, 0, 0);
            column.Controls.Add(torpedoDudNote);

            torpedoState = Widgets.Wrapped("", Look.Base, Look.Dim, inner);
            torpedoState.Margin = new Padding(22, 2, 0, 4);
            column.Controls.Add(torpedoState);
            foreach (Control c in new Control[] { torpedoOn, torpedoTitle, torpedoState })
                tips.SetToolTip(c, TorpedoFaults.LaunchNote);

            FlowLayoutPanel torpedoStack = new FlowLayoutPanel();
            torpedoStack.FlowDirection = FlowDirection.TopDown;
            torpedoStack.WrapContents = false;
            torpedoStack.AutoSize = true;
            torpedoStack.AutoSizeMode = AutoSizeMode.GrowAndShrink;
            torpedoStack.Margin = new Padding(0, 0, 0, 0);
            torpedoFields = torpedoStack;
            column.Controls.Add(torpedoStack);

            torpedoGroups = new CheckBox[TorpedoFaults.Groups.Length];
            for (int i = 0; i < torpedoGroups.Length; i++)
            {
                TorpedoGroup group = TorpedoFaults.Groups[i];
                CheckBox box = new CheckBox();
                box.AutoSize = true;
                box.Text = group.Name;
                box.CheckedChanged += delegate { if (!binding) { group.Set(desired, box.Checked); Sync(); } };
                tips.SetToolTip(box, group.Tip);
                torpedoStack.Controls.Add(Fields(new Control[] { box }));
                torpedoGroups[i] = box;
            }

            torpedoRate = Widgets.Num((decimal)desired.TorpedoRate, (decimal)PatchState.TorpedoRateMin,
                (decimal)PatchState.TorpedoRateMax, 1, 0.1m, 72);
            torpedoRate.ValueChanged += delegate { if (!binding) { desired.TorpedoRate = (double)torpedoRate.Value; Sync(); } };
            Label torpedoRateLabel = Widgets.Label("Fault rate ×", Look.Base, Look.Dim);
            tips.SetToolTip(torpedoRate, TorpedoFaults.RateTip);
            tips.SetToolTip(torpedoRateLabel, TorpedoFaults.RateTip);
            torpedoStack.Controls.Add(Fields(new Control[] { torpedoRateLabel, torpedoRate }));

            torpedoNote = Widgets.Wrapped("", Look.Base, Look.Warn, inner);
            torpedoNote.Margin = new Padding(22, 2, 0, 12);
            column.Controls.Add(torpedoNote);

            // ---- real hydrophones
            hydroOn = new CheckBox();
            hydroOn.AutoSize = true;
            hydroOn.Text = "";
            hydroTitle = Widgets.Label(Hydrophones.PatchName, Look.Bold, SystemColors.ControlText);
            column.Controls.Add(Row(hydroOn, hydroTitle));
            hydroOn.CheckedChanged += delegate { if (!binding) { desired.HydrophonesApplied = hydroOn.Checked; Sync(); } };

            hydroState = Widgets.Wrapped("", Look.Base, Look.Dim, inner);
            hydroState.Margin = new Padding(22, 2, 0, 4);
            column.Controls.Add(hydroState);
            foreach (Control c in new Control[] { hydroOn, hydroTitle, hydroState })
                tips.SetToolTip(c, Hydrophones.Tip);

            hydroChart = new CheckBox();
            hydroChart.AutoSize = true;
            hydroChart.Text = Hydrophones.ChartLabel;
            hydroChart.CheckedChanged += delegate { if (!binding) { desired.HydrophonesChart = hydroChart.Checked; Sync(); } };
            hydroNotepad = new CheckBox();
            hydroNotepad.AutoSize = true;
            hydroNotepad.Text = Hydrophones.NotepadLabel;
            hydroNotepad.CheckedChanged += delegate { if (!binding) { desired.HydrophonesNotepad = hydroNotepad.Checked; Sync(); } };
            tips.SetToolTip(hydroNotepad, Hydrophones.NotepadTip);
            hydroFields = Fields(new Control[] { hydroChart, hydroNotepad });
            ((FlowLayoutPanel)hydroFields).FlowDirection = FlowDirection.TopDown;  // two long labels
            column.Controls.Add(hydroFields);

            hydroNote = Widgets.Wrapped("", Look.Base, Look.Warn, inner);
            hydroNote.Margin = new Padding(22, 2, 0, 12);
            column.Controls.Add(hydroNote);

            // ---- starboard motor zone fix
            zoneOn = new CheckBox();
            zoneOn.AutoSize = true;
            zoneOn.Text = "";
            zoneTitle = Widgets.Label(MotorZoneFix.PatchName, Look.Bold, SystemColors.ControlText);
            column.Controls.Add(Row(zoneOn, zoneTitle));
            zoneOn.CheckedChanged += delegate { if (!binding) { desired.MotorZoneFixApplied = zoneOn.Checked; Sync(); } };

            zoneState = Widgets.Wrapped("", Look.Base, Look.Dim, inner);
            zoneState.Margin = new Padding(22, 2, 0, 12);
            column.Controls.Add(zoneState);

            string zoneTip = "The GWX damage model, used by OAE and GWX-KC, puts the starboard electric motor in the "
                + "bow quarters instead of the electric engine room. The damage screen then shows "
                + "its damage there, and only a repair team sent to the bow quarters repairs it."
                + Environment.NewLine
                + "This puts it back in the electric engine room, as in the stock game. APE keeps "
                + "a copy of the file as it was and puts it back when you uncheck this."
                + Environment.NewLine
                + "The game reads it at startup, so it takes effect the next time you start SH3.";
            tips.SetToolTip(zoneOn, zoneTip);
            tips.SetToolTip(zoneTitle, zoneTip);
            tips.SetToolTip(zoneState, zoneTip);

            // ---- no contact prompt
            contactOn = new CheckBox();
            contactOn.AutoSize = true;
            contactOn.Text = "";
            contactTitle = Widgets.Label("No contact prompt", Look.Bold, SystemColors.ControlText);
            column.Controls.Add(Row(contactOn, contactTitle));
            contactOn.CheckedChanged += delegate { if (!binding) { desired.NoContactPromptApplied = contactOn.Checked; Sync(); } };

            contactState = Widgets.Wrapped("", Look.Base, Look.Dim, inner);
            contactState.Margin = new Padding(22, 2, 0, 12);
            column.Controls.Add(contactState);

            return column;
        }

        void AddDepth(FlowLayoutPanel into, string label, string unit, double min, double max,
            int decimals, decimal step, string tip, Func<double> get, Action<double> set)
        {
            AddDepth(into, label, unit, (decimal)min, (decimal)max, decimals, step, tip, get, set);
        }

        void AddDepth(FlowLayoutPanel into, string label, string unit, decimal min, decimal max,
            int decimals, decimal step, string tip, Func<double> get, Action<double> set)
        {
            NumericUpDown box = Widgets.Num((decimal)get(), min, max, decimals, step, 72);
            box.ValueChanged += delegate { if (!binding) { set((double)box.Value); Sync(); } };
            Label name = Widgets.Label(label, Look.Base, Look.Dim);
            name.AutoSize = false;
            name.Width = 110;
            Label units = Widgets.Label(unit, Look.Base, Look.Dim);
            tips.SetToolTip(box, tip);
            tips.SetToolTip(name, tip);
            into.Controls.Add(Fields(new Control[] { name, box, units }));
            DepthField f = new DepthField();
            f.Box = box;
            f.Get = get;
            depthInputs.Add(f);
        }

        Site SiteOf(string patchId, string siteId)
        {
            foreach (Site s in session.Manifest.Patch(patchId).Sites)
                if (s.Id == siteId) return s;
            throw new PatchException("Manifest has no site '" + siteId + "'.");
        }

        static Control Row(CheckBox box, Label title)
        {
            FlowLayoutPanel row = new FlowLayoutPanel();
            row.FlowDirection = FlowDirection.LeftToRight;
            row.WrapContents = false;
            row.AutoSize = true;
            row.AutoSizeMode = AutoSizeMode.GrowAndShrink;
            row.Margin = new Padding(0, 8, 0, 0);
            box.Margin = new Padding(0, 2, 4, 0);
            title.Margin = new Padding(0, 4, 0, 0);
            row.Controls.Add(box);
            row.Controls.Add(title);
            return row;
        }

        static Control Fields(Control[] controls)
        {
            FlowLayoutPanel row = new FlowLayoutPanel();
            row.FlowDirection = FlowDirection.LeftToRight;
            row.WrapContents = false;
            row.AutoSize = true;
            row.AutoSizeMode = AutoSizeMode.GrowAndShrink;
            row.Margin = new Padding(22, 2, 0, 2);
            foreach (Control c in controls)
            {
                c.Margin = c is NumericUpDown
                    ? new Padding(0, 0, 6, 0)
                    : new Padding(0, 4, 8, 0);
                row.Controls.Add(c);
            }
            return row;
        }

        // -- right column: the review list -------------------------------------

        Control BuildRightColumn()
        {
            Panel p = new Panel();
            p.Dock = DockStyle.Fill;
            p.Padding = new Padding(10, 14, 18, 14);
            p.BackColor = Look.Page;

            reviewHeading = Widgets.Label("What will change", Look.Heading, SystemColors.ControlText);
            reviewHeading.Location = new Point(6, 10);
            p.Controls.Add(reviewHeading);

            reviewCount = new Label();
            reviewCount.Font = Look.Base;
            reviewCount.ForeColor = Look.Dim;
            reviewCount.AutoSize = false;
            reviewCount.TextAlign = ContentAlignment.MiddleRight;
            reviewCount.Anchor = AnchorStyles.Top | AnchorStyles.Right;
            reviewCount.Size = new Size(200, 20);
            reviewCount.Location = new Point(p.ClientSize.Width - 220, 12);
            p.Controls.Add(reviewCount);

            reviewList = new Panel();
            reviewList.BackColor = Color.White;
            reviewList.BorderStyle = BorderStyle.FixedSingle;
            reviewList.AutoScroll = true;
            reviewList.Location = new Point(6, 38);
            reviewList.Anchor = AnchorStyles.Top | AnchorStyles.Left
                              | AnchorStyles.Right | AnchorStyles.Bottom;
            reviewList.Size = new Size(p.ClientSize.Width - 30, p.ClientSize.Height - 56);
            reviewList.Resize += delegate { RenderReview(); };
            p.Controls.Add(reviewList);
            return p;
        }

        // -- commit bar ---------------------------------------------------------

        Control BuildCommitBar()
        {
            Panel p = new Panel();
            p.Dock = DockStyle.Bottom;
            p.Height = 58;
            p.Padding = new Padding(18, 12, 18, 12);
            p.BackColor = Color.White;

            apply = new Button();
            apply.Dock = DockStyle.Right;
            apply.Width = 220;
            apply.Height = 32;
            apply.Click += delegate { Commit(); };

            commitNote = new Label();
            commitNote.Dock = DockStyle.Fill;
            commitNote.ForeColor = Look.Dim;
            commitNote.TextAlign = ContentAlignment.MiddleLeft;
            commitNote.Text = "APE checks the original bytes at every site before it writes any "
                + "of them. Unchecking a feature and applying puts them back — that is the "
                + "uninstaller.";
            commitNote.Padding = new Padding(0, 0, 12, 0);

            p.Controls.Add(commitNote);
            p.Controls.Add(apply);
            return p;
        }

        void SetTabOrder()
        {
            // Top to bottom through the left column, ending on Apply.
            List<Control> order = new List<Control>(new Control[] { hullOn, hullMin, hullMax,
                dieselOn, rate, bandLo, bandHi, dieselMessage, crushOn, crushTime, depthOn });
            foreach (DepthField f in depthInputs) order.Add(f.Box);
            order.Add(torpedoOn);
            order.AddRange(torpedoGroups);
            order.Add(torpedoRate);
            order.Add(hydroOn);
            order.Add(hydroChart);
            order.Add(hydroNotepad);
            order.Add(zoneOn);
            order.Add(contactOn);
            order.Add(apply);
            for (int i = 0; i < order.Count; i++)
            {
                order[i].TabIndex = i;
                order[i].TabStop = true;
            }
        }

        // -- rendering ----------------------------------------------------------

        void Sync()
        {
            binding = true;
            try
            {
                InstallReport install = session.Install;
                bool supported = install.Supported;
                bool dieselAvailable = supported && install.Available(Manifest.DieselPatchId);

                RenderHeader(install);

                // ---- hull
                hullOn.Enabled = supported;
                hullOn.Checked = desired.HullApplied;
                hullTitle.ForeColor = supported ? SystemColors.ControlText : Look.Dim;
                hullMin.Enabled = hullMax.Enabled = supported && desired.HullApplied;
                hullMin.Value = Clamp(desired.HullMin, hullMin);
                hullMax.Value = Clamp(desired.HullMax, hullMax);
                Widgets.SetWrappedText(hullState, desired.HullApplied
                    ? "APE is applied. Unchecking it and applying puts h.sie's own 5–20% roll back."
                    : "Not applied — h.sie's own 5–20% roll is untouched.",
                    hullState.Width);
                string hullProblem =
                    !desired.HullValid ? "The minimum must not be above the maximum."
                    : desired.HullApplied && desired.HullRepairsNothing
                        ? "The crew repairs nothing, but APE stays applied — that is not the "
                          + "same as unchecking."
                    : "";
                Widgets.SetWrappedText(hullNote, hullProblem, hullNote.Width);
                hullNote.Visible = hullProblem.Length > 0;

                // ---- diesel
                dieselOn.Enabled = dieselAvailable;
                dieselOn.Checked = desired.DieselApplied && dieselAvailable;
                dieselTitle.ForeColor = dieselAvailable ? SystemColors.ControlText : Look.Dim;

                bool fieldsLive = dieselAvailable && desired.DieselApplied;
                rate.Enabled = bandLo.Enabled = bandHi.Enabled = dieselMessage.Enabled = fieldsLive;
                // Only when it differs: setting it moves the cursor.
                if (dieselMessage.Text != desired.DieselMessage) dieselMessage.Text = desired.DieselMessage;
                rate.Value = Clamp((decimal)desired.Rate, rate);
                bandLo.Value = Clamp((decimal)desired.BandLo, bandLo);
                bandHi.Value = Clamp((decimal)desired.BandHi, bandHi);
                dieselFields.Visible = dieselAvailable;
                statsBox.Visible = dieselAvailable;

                if (!dieselAvailable)
                {
                    // The state a real user meets first: h.sie's own Diesel Damage
                    // switch is off in every surveyed install.
                    Widgets.SetWrappedText(dieselState, supported
                        ? "Unavailable — h.sie's own Diesel Damage switch is off in this install, "
                          + "so the code APE would tune never runs."
                        : "Unavailable — APE does not recognise this install.",
                        dieselState.Width);
                    Widgets.SetWrappedText(dieselState2, supported
                        ? "Turn it on in HsieOptionsSelector, then reopen APE. APE doesn't switch "
                          + "it on for you."
                        : "", dieselState2.Width);
                    dieselState2.Visible = supported;
                    dieselNote.Visible = false;
                }
                else
                {
                    Widgets.SetWrappedText(dieselState, desired.DieselApplied
                        ? "APE is applied. Unchecking it and applying puts h.sie's own damage "
                          + "model back."
                        : "Not applied — h.sie's own damage model is untouched.",
                        dieselState.Width);
                    dieselState2.Visible = false;

                    rateUnitLabel.Text = desired.IsTestRate
                        ? "events per 10,000 hours — test range, not a play value"
                        : "events per 10,000 hours of running";
                    rateUnitLabel.ForeColor = desired.IsTestRate ? Look.Warn : Look.Dim;

                    string dieselProblem =
                        !desired.BandValid ? "The band needs a low end above 0 and below the high end."
                        : !desired.RateValid ? "The rate must be above 0 and at or below "
                              + Fmt.Int((int)PatchState.RateCeiling) + "."
                        : desired.DieselMessageProblem != null ? desired.DieselMessageProblem
                        : desired.UnderFloat32Epsilon
                            ? "That rate is finer than the game could otherwise resolve. It works "
                              + "only because APE replaces h.sie's probability helper."
                        : desired.IsTestRate
                            ? "That rate is a test value, far above anything a real patrol would "
                              + "produce -- it exists to run the blackbox procedure through APE, "
                              + "not to ship with."
                        : "";
                    Widgets.SetWrappedText(dieselNote, dieselProblem, dieselNote.Width);
                    dieselNote.ForeColor = !desired.DieselValid ? Look.Warn
                        : desired.IsTestRate ? Look.Warn
                        : Look.Dim;
                    dieselNote.Visible = dieselProblem.Length > 0;

                    RenderStats();
                }

                RenderCrush(install, supported);
                RenderDepth(install, supported);
                RenderTorpedoes(install, supported);
                RenderHydrophones(install, supported);
                RenderZoneFix(install, supported);
                RenderContactPrompt(supported);
                RenderReview();
                RenderApplyButton();
            }
            finally
            {
                binding = false;
            }
        }

        void RenderCrush(InstallReport install, bool supported)
        {
            bool available = supported && install.Available(CrushTime.PatchId);
            bool applied = supported && install.Applied(CrushTime.PatchId);
            bool usable = available || applied;

            crushOn.Enabled = usable;
            crushOn.Checked = desired.CrushApplied && usable;
            crushTitle.ForeColor = usable ? SystemColors.ControlText : Look.Dim;
            crushTime.Enabled = usable && desired.CrushApplied;
            crushTime.Value = Clamp(desired.CrushTime, crushTime);
            crushFields.Visible = usable;

            int classes = 0;
            List<string> leftAlone = new List<string>();
            foreach (UBoatZon b in install.UBoats)
            {
                string why = Review.LeftAlone(b);
                if (why == null) classes++;
                else leftAlone.Add(why);
            }

            string state =
                !supported ? "Unavailable — APE does not recognise this install."
                : !usable ? "Unavailable — APE found no playable U-boat .zon file under "
                            + "data/Submarine that it can write."
                : desired.CrushApplied && applied
                    ? "APE is applied to " + Fmt.Int(classes) + " U-boat classes. Unchecking it "
                      + "and applying puts each class's own crush speed back."
                : desired.CrushApplied
                    ? "Sets the crush speed of " + Fmt.Int(classes) + " playable U-boat classes."
                : "Not applied — each U-boat keeps its own crush speed.";
            Widgets.SetWrappedText(crushState, state, crushState.Width);

            string problem = !desired.CrushTimeValid
                ? "The crush time must be from " + Fmt.Int(PatchState.CrushTimeMin) + " to "
                  + Fmt.Int(PatchState.CrushTimeMax) + " seconds."
                : string.Join(" ", leftAlone.ToArray());
            Widgets.SetWrappedText(crushNote, problem, crushNote.Width);
            crushNote.Visible = problem.Length > 0;
        }

        void RenderContactPrompt(bool supported)
        {
            contactOn.Enabled = supported;
            contactOn.Checked = desired.NoContactPromptApplied;
            contactTitle.ForeColor = supported ? SystemColors.ControlText : Look.Dim;
            Widgets.SetWrappedText(contactState, supported ? Review.ContactPromptText
                : "Unavailable — APE does not recognise this install.", contactState.Width);
        }

        void RenderZoneFix(InstallReport install, bool supported)
        {
            bool usable = supported && install.Available(MotorZoneFix.PatchId);
            bool applied = supported && install.Applied(MotorZoneFix.PatchId);
            ZonesCfg z = install.Zones;

            zoneOn.Enabled = usable;
            zoneOn.Checked = desired.MotorZoneFixApplied && usable;
            zoneTitle.ForeColor = usable ? SystemColors.ControlText : Look.Dim;

            string state =
                !supported ? "Unavailable — APE does not recognise this install."
                : z.State == ZonesState.Absent ? "Unavailable — this install has no "
                    + MotorZoneFix.RelativePath + "."
                : z.State == ZonesState.NotNeeded ? "Not needed — this install already puts the "
                    + "starboard electric motor in the electric engine room."
                : z.State == ZonesState.ChangedByOtherMod ? "Unavailable — "
                    + MotorZoneFix.RelativePath + " was changed by another mod after APE wrote it. "
                    + "APE leaves it alone."
                : z.State == ZonesState.Unreadable ? "Unavailable — APE cannot read "
                    + MotorZoneFix.RelativePath + " safely (" + z.Problem + "). APE leaves it alone."
                : desired.MotorZoneFixApplied && applied
                    ? "APE is applied. Unchecking it and applying puts this install's own file back."
                : desired.MotorZoneFixApplied
                    ? "Moves the starboard electric motor back into the electric engine room."
                : "Not applied — this install puts the starboard electric motor in the bow "
                    + "quarters, so its damage shows there and is repaired from there.";
            Widgets.SetWrappedText(zoneState, state, zoneState.Width);
        }

        void RenderDepth(InstallReport install, bool supported)
        {
            bool available = supported && install.Available(DepthStress.PatchId);
            bool deployed = supported && install.Applied(DepthStress.PatchId);

            depthOn.Enabled = available;
            depthOn.Checked = desired.DepthApplied && available;
            depthTitle.ForeColor = available ? SystemColors.ControlText : Look.Dim;
            bool fieldsLive = available && desired.DepthApplied;
            foreach (DepthField f in depthInputs)
            {
                f.Box.Enabled = fieldsLive;
                f.Box.Value = Clamp((decimal)f.Get(), f.Box);
            }
            motorMessage.Enabled = fieldsLive && desired.MotorDamage > 0;
            if (motorMessage.Text != desired.MotorMessage) motorMessage.Text = desired.MotorMessage;
            depthFields.Visible = supported;

            string state =
                !supported ? "Unavailable — APE does not recognise this install."
                : !available ? "Unavailable — this build of APE carries no depth-stress module."
                : desired.DepthApplied && deployed
                    ? "APE is applied. Unchecking it and applying removes depth stress."
                : desired.DepthApplied
                    ? "Depth stress begins at 100 m. " + DepthStress.LaunchNote
                : "Not applied — depth costs a boat nothing until crush depth.";
            Widgets.SetWrappedText(depthState, state, depthState.Width);

            // h.sie's clock code goes in with depth stress where it's missing
            // (ticket 36). Only an exe APE can't add it to is worth a word.
            ClockCaveState clock = install.ClockCave.State;
            string problem = desired.DepthApplied && !desired.DepthStressValid
                ? "A depth-stress value is out of range. Hover a field to see what it allows."
                : supported && desired.DepthApplied && desired.MotorMessageProblem != null
                ? desired.MotorMessageProblem
                : !supported || !desired.DepthApplied || clock == ClockCaveState.NotNeeded
                  || clock == ClockCaveState.Missing || clock == ClockCaveState.Applied ? ""
                : "This " + PatchSession.Sh3ExeName + " lacks h.sie's clock code that depth stress "
                    + "reads, and APE cannot add it (" + install.ClockCave.Problem + "). Depth "
                    + "stress will do nothing here.";
            Widgets.SetWrappedText(depthNote, problem, depthNote.Width);
            depthNote.Visible = problem.Length > 0;
        }

        void RenderTorpedoes(InstallReport install, bool supported)
        {
            bool available = supported && install.Available(TorpedoFaults.PatchId);
            bool deployed = supported && install.Applied(TorpedoFaults.PatchId);

            torpedoOn.Enabled = available;
            torpedoOn.Checked = desired.TorpedoFaultsApplied && available;
            torpedoTitle.ForeColor = available ? SystemColors.ControlText : Look.Dim;
            torpedoDudNote.Visible = torpedoOn.Checked;

            string state =
                !supported ? "Unavailable — APE does not recognise this install."
                : !available ? "Unavailable — this build of APE carries no torpedo faults module."
                : desired.TorpedoFaultsApplied && deployed
                    ? "APE is applied. Unchecking it and applying brings the game's and h.sie's "
                      + "own torpedo failures back."
                : desired.TorpedoFaultsApplied
                    ? "Replaces the game's and h.sie's torpedo failures. " + TorpedoFaults.LaunchNote
                : "Not applied — the game's and h.sie's own torpedo failures are untouched.";
            Widgets.SetWrappedText(torpedoState, state, torpedoState.Width);

            bool fieldsLive = available && desired.TorpedoFaultsApplied;
            for (int i = 0; i < torpedoGroups.Length; i++)
            {
                torpedoGroups[i].Enabled = fieldsLive;
                torpedoGroups[i].Checked = TorpedoFaults.Groups[i].On(desired);
            }
            torpedoRate.Enabled = fieldsLive;
            torpedoRate.Value = Clamp((decimal)desired.TorpedoRate, torpedoRate);
            torpedoFields.Visible = supported;

            string problem = fieldsLive && !desired.TorpedoRateValid
                ? "The fault rate is out of range: " + Fmt.F1(PatchState.TorpedoRateMin) + " to "
                    + Fmt.F1(PatchState.TorpedoRateMax) + "."
                : "";
            Widgets.SetWrappedText(torpedoNote, problem, torpedoNote.Width);
            torpedoNote.Visible = problem.Length > 0;
        }

        void RenderHydrophones(InstallReport install, bool supported)
        {
            bool usable = Hydrophones.Usable(install);
            hydroOn.Enabled = usable;
            hydroOn.Checked = desired.HydrophonesApplied && usable;
            hydroTitle.ForeColor = usable ? SystemColors.ControlText : Look.Dim;
            Widgets.SetWrappedText(hydroState, Hydrophones.Status(install, desired), hydroState.Width);

            bool hasChart = install.Propellers != PropellerSounds.Other;
            hydroChart.Enabled = usable && desired.HydrophonesApplied && !desired.HydrophonesNotepad && hasChart;
            hydroChart.Checked = desired.HydrophonesChart && !desired.HydrophonesNotepad && hasChart;
            tips.SetToolTip(hydroChart, Hydrophones.ChartTipFor(install.Propellers));
            hydroNotepad.Enabled = usable && desired.HydrophonesApplied;
            hydroNotepad.Checked = desired.HydrophonesNotepad;
            hydroFields.Visible = supported;

            string warning = Hydrophones.Warning(install, desired);
            if (usable && desired.HydrophonesApplied && !desired.HydrophonesNotepad && !hasChart)
                warning = (Hydrophones.NoChartNote + "\n" + warning).Trim();
            Widgets.SetWrappedText(hydroNote, warning, hydroNote.Width);
            hydroNote.Visible = warning.Length > 0;
        }

        static decimal Clamp(decimal v, NumericUpDown n)
        {
            return v < n.Minimum ? n.Minimum : (v > n.Maximum ? n.Maximum : v);
        }

        void RenderHeader(InstallReport install)
        {
            header.BackColor = install.Supported ? Color.White : Look.Refused;
            verdict.Text = install.Supported ? "Install verified" : "Install refused";
            verdict.ForeColor = install.Supported ? SystemColors.ControlText : Look.Warn;
            verdictSub.Text = install.Supported
                ? "APE will only write when hsie has been installed."
                : "APE won't write without hsie installed.";

            rowPath.Text = "path      " + install.InstallPath;
            rowBuild.Text = "h.sie     " + install.HsieVersion
                + "   sha " + install.ShortSha + "…" + "   APE " + ApeVersion.Shown;
        }

        void RenderStats()
        {
            statsBox.SuspendLayout();
            statsBox.Controls.Clear();
            foreach (ReviewLine line in Review.DieselStats(desired))
            {
                Label l = Widgets.Label(line.Text, Look.Mono, line.Warn ? Look.Warn : Look.Dim);
                l.Margin = new Padding(0, 0, 0, 1);
                statsBox.Controls.Add(l);
            }
            statsBox.ResumeLayout();
        }

        void RenderReview()
        {
            if (reviewList == null) return;
            WritePlan plan = session.Plan(desired);
            Review review = Review.Build(session.Install, plan, desired);

            reviewCount.Text = review.FeatureCount == 0
                ? ""
                : Fmt.Int(review.FeatureCount)
                  + (review.FeatureCount == 1 ? " feature" : " features");

            reviewList.SuspendLayout();
            reviewList.Controls.Clear();

            int width = reviewList.ClientSize.Width - 34;
            if (width < 120) width = 120;
            int y = 12;

            if (review.Empty)
            {
                Label l = Widgets.Wrapped(review.NothingText ?? "", Look.Base,
                    review.NothingIsWarning ? Look.Warn : Look.Dim, width);
                l.Location = new Point(16, y);
                reviewList.Controls.Add(l);
            }
            else
            {
                foreach (ReviewGroup group in review.Groups)
                {
                    Label title = Widgets.Wrapped(group.Title, Look.Bold,
                        SystemColors.ControlText, width);
                    title.Location = new Point(16, y);
                    reviewList.Controls.Add(title);
                    y += title.Height + 6;

                    foreach (ReviewLine line in group.Lines)
                    {
                        Label l = Widgets.Wrapped("•  " + line.Text, Look.Base,
                            line.Warn ? Look.Warn : SystemColors.ControlText, width);
                        l.Location = new Point(16, y);
                        reviewList.Controls.Add(l);
                        y += l.Height + 4;
                    }
                    y += 12;
                }
                Label foot = Widgets.Wrapped(review.Footnote, Look.Base, Look.Dim, width);
                foot.Location = new Point(16, y);
                reviewList.Controls.Add(foot);
            }
            reviewList.ResumeLayout();
        }

        void RenderApplyButton()
        {
            bool valid = (!desired.HullApplied || desired.HullValid)
                      && (!desired.DieselApplied || desired.DieselValid)
                      && (!desired.CrushApplied || desired.CrushTimeValid)
                      && (!desired.DepthApplied || (desired.DepthStressValid && desired.MotorMessageProblem == null))
                      && (!desired.TorpedoFaultsApplied || desired.TorpedoRateValid);
            bool anything = !session.Plan(desired).Empty;

            apply.Enabled = session.Install.Supported && valid && anything;
            apply.Text = !session.Install.Supported ? "Nothing to apply"
                       : !valid ? "Fix the values above"
                       : anything ? "Apply changes"
                       : "Nothing to apply";
        }

        // -- committing ---------------------------------------------------------

        void Commit()
        {
            WriteReport report;
            try
            {
                report = session.Apply(desired);
            }
            catch (Exception e)
            {
                MessageBox.Show(this, e.Message, "APE could not apply your changes",
                    MessageBoxButtons.OK, MessageBoxIcon.Error);
                return;
            }

            if (!report.Ok && report.ForeignWrite)
            {
                DialogResult choice = MessageBox.Show(this, report.Message + Environment.NewLine
                    + Environment.NewLine + "Apply anyway, overwriting your edit with APE's value?",
                    "hsie.ini holds a value APE did not write",
                    MessageBoxButtons.YesNo, MessageBoxIcon.Warning, MessageBoxDefaultButton.Button2);
                if (choice == DialogResult.Yes)
                {
                    try
                    {
                        report = session.Apply(desired, true);
                    }
                    catch (Exception e)
                    {
                        MessageBox.Show(this, e.Message, "APE could not apply your changes",
                            MessageBoxButtons.OK, MessageBoxIcon.Error);
                        return;
                    }
                }
                else
                {
                    Reopen();
                    return;
                }
            }

            if (!report.Ok)
            {
                MessageBox.Show(this, report.Message, "APE wrote nothing",
                    MessageBoxButtons.OK, MessageBoxIcon.Warning);
                Reopen();
                return;
            }

            MessageBox.Show(this, Confirmation(report), "Applied",
                MessageBoxButtons.OK, MessageBoxIcon.Information);
            Reopen();
        }

        static string Confirmation(WriteReport report)
        {
            if (report.SitesWritten.Count == 0)
                return "Nothing needed changing — your install already holds these settings.";

            List<string> lines = new List<string>();
            lines.Add(report.Message);
            lines.Add("");
            foreach (string site in report.SitesWritten) lines.Add("  " + site);
            return string.Join(Environment.NewLine, lines.ToArray());
        }

        /// <summary>Re-read the install so the window keeps describing it, and
        /// carry the player's own choices forward rather than resetting them.</summary>
        void Reopen()
        {
            session = PatchSession.Open(session.Install.InstallPath, session.Manifest);
            desired = session.Current.Clone();
            Sync();
        }
    }
}
