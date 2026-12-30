// The diesel report: what the crew says after a diesel has taken damage.
//
// It is one line of data/Menu/en_menu.txt (gui-patcher ticket 16), and the
// player's to write: in a translated install it holds a text APE has never seen,
// so whatever stands there counts as valid. The file holds one byte per character
// and doesn't say which alphabet it is in. APE takes Windows' own setting for
// programs without Unicode.

using System;
using System.Text;

namespace ApePatcher
{
    public static class DieselReport
    {
        public const int MaxLength = 120;

        static readonly Encoding ByteExact = Encoding.GetEncoding(28591);   // as IniFile holds the file

        /// <summary>The alphabet of the game's texts, seamed so the tests don't
        /// depend on the machine they run on.</summary>
        internal static Encoding GameText = Encoding.Default;

        /// <summary>A text as IniFile holds it, one char per byte, as the player
        /// reads it.</summary>
        public static string FromFile(string raw)
        {
            return GameText.GetString(ByteExact.GetBytes(raw));
        }

        public static string ToFile(string text)
        {
            return ByteExact.GetString(GameText.GetBytes(text));
        }

        /// <summary>What is wrong with a text the player typed, or null.</summary>
        public static string Problem(string text)
        {
            text = text.Trim();
            if (text.Length > MaxLength)
                return "The message is too long: " + Fmt.Int(text.Length) + " characters, at most "
                    + Fmt.Int(MaxLength) + ".";
            foreach (char c in text)
            {
                if (c == '%' || c == '|')
                    return "The message can't contain " + c + ", which means something else to the game.";
                if (char.IsControl(c))
                    return "The message must be one line of plain text.";
            }
            // Windows swaps a character it can't store for a similar one or a
            // question mark, so what comes back has to be what went in.
            string back = FromFile(ToFile(text));
            if (!string.Equals(back, text, StringComparison.Ordinal))
            {
                for (int i = 0; i < text.Length; i++)
                    if (i >= back.Length || back[i] != text[i])
                        return "The message can't contain " + Shown(text, i)
                            + ": Windows' language for non-Unicode programs doesn't have it.";
                return "The message has a character that Windows' language for non-Unicode programs "
                    + "doesn't have.";
            }
            // Where a character takes two bytes, the second can be one of these.
            foreach (char b in ToFile(text))
                if (b < ' ' || b == '%' || b == '|')
                    return "The message has a character the game can't show.";
            return null;
        }

        static string Shown(string text, int i)
        {
            return char.IsHighSurrogate(text[i]) && i + 1 < text.Length
                ? text.Substring(i, 2) : text.Substring(i, 1);
        }
    }
}
