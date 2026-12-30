// The diesel report's text, which is the player's to write (gui-patcher ticket 16).

using System;
using System.IO;
using System.Text;
using ApePatcher;

namespace ApePatcher.Tests
{
    static class DieselReportTests
    {
        const string Hsie = "If we don't cut power now, we're risking a breakdown!";
        const string Default = "Diesel trouble, Kaleun - normal wear and tear.";
        const string German = "Dieselschaden, Herr Kaleun! Normaler Verschlei\u00df, wir k\u00fcmmern uns.";
        const string Russian = "\u041f\u043e\u043b\u043e\u043c\u043a\u0430 \u0434\u0438\u0437\u0435\u043b\u044f";

        static readonly Encoding Latin1 = Encoding.GetEncoding(28591);

        /// <summary>Run a case as on a machine whose non-Unicode programs use this
        /// code page.</summary>
        static void On(int codePage, Action test)
        {
            Encoding before = DieselReport.GameText;
            DieselReport.GameText = Encoding.GetEncoding(codePage);
            try { test(); }
            finally { DieselReport.GameText = before; }
        }

        static Fixtures.Install With(string text, int codePage)
        {
            Fixtures.Install fx = Fixtures.Stock(true);
            string raw = Latin1.GetString(Encoding.GetEncoding(codePage).GetBytes(text));
            File.WriteAllBytes(fx.MenuText, Latin1.GetBytes(fx.MenuTextContent().Replace(Hsie, raw)));
            return fx;
        }

        static string OnDisk(Fixtures.Install fx, int codePage)
        {
            byte[] raw = Latin1.GetBytes(IniFile.Load(fx.MenuText).Line("4893"));
            return Encoding.GetEncoding(codePage).GetString(raw);
        }

        static PatchState Diesel(PatchSession session, bool on)
        {
            PatchState d = session.Current.Clone();
            d.DieselApplied = on;
            return d;
        }

        static string ReviewText(PatchSession session, PatchState d)
        {
            StringBuilder sb = new StringBuilder();
            foreach (ReviewGroup g in Review.Build(session.Install, session.Plan(d), d).Groups)
                foreach (ReviewLine l in g.Lines) sb.AppendLine(l.Text);
            return sb.ToString();
        }

        public static void Test_OnHsiesEnglishLineTheWindowOpensWithApesDefault()
        {
            PatchSession session = Fixtures.Stock(true).Session();
            Check.Equal(Default, session.Current.DieselMessage, "APE's default");
        }

        public static void Test_ATranslatedInstallKeepsItsTextAndIsNotTakenForApplied()
        {
            On(1252, delegate
            {
                Fixtures.Install fx = With(German, 1252);
                string before = fx.MenuTextContent();
                PatchSession session = fx.Session();
                Check.Equal(German, session.Current.DieselMessage, "the text in the file shows");
                Check.False(session.Install.Applied(Manifest.DieselPatchId), "a text alone is not APE applied");
                Check.True(session.Plan(session.Current.Clone()).Empty, "nothing to do on opening");

                WriteReport report = session.Apply(Diesel(session, true));
                Check.True(report.Ok, "applies at once: " + report.Message);
                Check.False(report.ForeignWrite, "without a warning");
                Check.Equal(before, fx.MenuTextContent(), "en_menu.txt is untouched");
            });
        }

        public static void Test_AnotherFeatureAppliesOverAPlayersText()
        {
            On(1252, delegate
            {
                Fixtures.Install fx = With(German, 1252);
                PatchSession session = fx.Session();
                PatchState d = session.Current.Clone();
                d.HullApplied = true;
                Check.True(session.Apply(d).Ok, "hull repair alone");
                Check.Equal("4893=" + German, OnDisk(fx, 1252), "the text stays");
            });
        }

        public static void Test_ATypedTextIsWrittenInWindowsAlphabetAndReadBack()
        {
            foreach (int page in new int[] { 1252, 1251 })
            {
                int codePage = page;
                string text = page == 1251 ? Russian : German;
                On(codePage, delegate
                {
                    Fixtures.Install fx = Fixtures.Stock(true);
                    PatchSession session = fx.Session();
                    PatchState d = Diesel(session, true);
                    d.DieselMessage = "  " + text + " ";
                    Check.Contains(text, ReviewText(session, d), "the review quotes it");
                    Check.True(session.Apply(d).Ok, "apply");
                    Check.Equal("4893=" + text, OnDisk(fx, codePage), "in the file, trimmed");

                    PatchSession again = fx.Session();
                    Check.Equal(text, again.Current.DieselMessage, "read back");
                    Check.True(again.Install.Applied(Manifest.DieselPatchId), "applied");
                    Check.True(again.Plan(again.Current.Clone()).Empty, "nothing left to do");

                    PatchState rate = again.Current.Clone();
                    rate.Rate = 3;
                    Check.DoesNotContain(text, ReviewText(again, rate), "quoted only when it changes");
                });
            }
        }

        public static void Test_AnEmptyFieldMeansApesDefault()
        {
            On(1252, delegate
            {
                foreach (string empty in new string[] { "", "   " })
                {
                    Fixtures.Install fx = With(German, 1252);
                    PatchSession session = fx.Session();
                    PatchState d = Diesel(session, true);
                    d.DieselMessage = empty;
                    Check.Contains(Default, ReviewText(session, d), "the review quotes the default");
                    Check.True(session.Apply(d).Ok, "apply");
                    Check.Equal("4893=" + Default, OnDisk(fx, 1252), "the default is written");
                }
            });
        }

        public static void Test_UntickingKeepsAPlayersText()
        {
            On(1252, delegate
            {
                Fixtures.Install fx = Fixtures.Stock(true);
                byte[] exe = fx.ExeBytes();
                PatchSession session = fx.Session();
                PatchState d = Diesel(session, true);
                d.DieselMessage = German;
                Check.True(session.Apply(d).Ok, "apply");

                PatchSession applied = fx.Session();
                Check.True(applied.Apply(Diesel(applied, false)).Ok, "untick");
                Check.Bytes(exe, fx.ExeBytes(), "sh3.exe is back");
                Check.Equal("4893=" + German, OnDisk(fx, 1252), "the player's text stays");

                PatchSession after = fx.Session();
                Check.False(after.Install.Applied(Manifest.DieselPatchId), "and doesn't read as applied");
                Check.Equal(German, after.Current.DieselMessage, "and is offered again");
            });
        }

        public static void Test_ATextThatBreaksTheLimitsIsRefusedAndNothingWritten()
        {
            On(1252, delegate
            {
                foreach (string bad in new string[] { new string('a', 121), "100% kaputt", "a|b", "a\nb",
                    Russian, "Silnik \u0142", "\ud83d\ude00" })
                {
                    Fixtures.Install fx = Fixtures.Stock(true);
                    byte[] exe = fx.ExeBytes();
                    string menu = fx.MenuTextContent();
                    PatchSession session = fx.Session();
                    PatchState d = Diesel(session, true);
                    d.DieselMessage = bad;
                    Check.False(d.DieselValid, "the window won't offer Apply: " + bad);
                    WriteReport report = session.Apply(d);
                    Check.False(report.Ok, "refused: " + bad);
                    Check.Contains("message", report.Message, "and says why");
                    Check.Bytes(exe, fx.ExeBytes(), "sh3.exe is untouched");
                    Check.Equal(menu, fx.MenuTextContent(), "en_menu.txt is untouched");
                }
                Check.Equal(null, DieselReport.Problem(new string('a', 120)), "120 characters are fine");
            });
        }

        public static void Test_ATextAlreadyInTheFileIsHeldToNoLimitUntilItIsEdited()
        {
            On(1252, delegate
            {
                string old = "50% | " + new string('x', 130);
                Fixtures.Install fx = With(old, 1252);
                PatchSession session = fx.Session();
                Check.True(session.Apply(Diesel(session, true)).Ok, "applies as it is");
                Check.Equal("4893=" + old, OnDisk(fx, 1252), "and stays as it is");

                PatchSession again = fx.Session();
                PatchState d = again.Current.Clone();
                d.DieselMessage += "x";
                Check.False(again.Apply(d).Ok, "but an edited one is checked");
            });
        }

        public static void Test_ATextInAnotherAlphabetSurvivesUntouched()
        {
            // Russian bytes on a Japanese Windows can't be read back faithfully.
            On(932, delegate
            {
                Fixtures.Install fx = With(Russian, 1251);
                string before = fx.MenuTextContent();
                PatchSession session = fx.Session();
                Check.True(session.Apply(Diesel(session, true)).Ok, "apply");
                Check.Equal(before, fx.MenuTextContent(), "every byte of the text stays");
            });
        }
    }
}
