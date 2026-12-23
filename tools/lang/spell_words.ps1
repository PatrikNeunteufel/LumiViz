<#
.SYNOPSIS
  Ask the Windows spell checker which words of a list are German and not English.

.DESCRIPTION
  Helper of build_words.py. Reads one word per line (UTF-8), writes the words that
  are valid German (de-DE or de-CH) and not valid English (en-GB or en-AU).
  Needed only when the word list is rebuilt; the audit itself reads words_de.txt
  and runs on machines without these dictionaries.
#>
param(
    [Parameter(Mandatory)] [string] $InFile,
    [Parameter(Mandatory)] [string] $OutFile
)
$ErrorActionPreference = 'Stop'
Add-Type -TypeDefinition @'
using System;
using System.Collections.Generic;
using System.Globalization;
using System.Runtime.InteropServices;
using System.Text;

[ComImport, Guid("7AB36653-1796-484B-BDFA-E74F1DB7C1DC")]
public class SpellCheckerFactoryClass { }

[ComImport, Guid("8E018A9D-2415-4677-BF08-794EA61F94BB"), InterfaceType(ComInterfaceType.InterfaceIsIUnknown)]
public interface ISpellCheckerFactory
{
    IntPtr SupportedLanguages { get; }
    [return: MarshalAs(UnmanagedType.Bool)] bool IsSupported([MarshalAs(UnmanagedType.LPWStr)] string tag);
    [return: MarshalAs(UnmanagedType.Interface)] ISpellChecker CreateSpellChecker([MarshalAs(UnmanagedType.LPWStr)] string tag);
}

[ComImport, Guid("B6FD0B71-E2BC-4653-8D05-F197E412770B"), InterfaceType(ComInterfaceType.InterfaceIsIUnknown)]
public interface ISpellChecker
{
    string LanguageTag { [return: MarshalAs(UnmanagedType.LPWStr)] get; }
    [return: MarshalAs(UnmanagedType.Interface)] IEnumSpellingError Check([MarshalAs(UnmanagedType.LPWStr)] string text);
}

[ComImport, Guid("803E3BD4-2828-4410-8290-418D1D73C762"), InterfaceType(ComInterfaceType.InterfaceIsIUnknown)]
public interface IEnumSpellingError { [PreserveSig] int Next(out IntPtr error); }

public static class WordCheck
{
    // ISpellingError::get_StartIndex is the first method behind IUnknown. Called
    // through the vtable, so that no interface id of the error object is needed.
    [UnmanagedFunctionPointer(CallingConvention.StdCall)]
    delegate int GetIndex(IntPtr self, out uint value);

    static int StartIndex(IntPtr error)
    {
        IntPtr method = Marshal.ReadIntPtr(Marshal.ReadIntPtr(error), 3 * IntPtr.Size);
        uint value;
        ((GetIndex)Marshal.GetDelegateForFunctionPointer(method, typeof(GetIndex)))(error, out value);
        return (int)value;
    }

    // One call per block of words, one word per line: a call per word takes minutes.
    const int BlockSize = 400;

    static HashSet<string> Valid(string[] tags, IEnumerable<string> input)
    {
        var words = new List<string>(new HashSet<string>(input));
        var valid = new HashSet<string>();
        var factory = (ISpellCheckerFactory)new SpellCheckerFactoryClass();
        int found = 0;
        foreach (var tag in tags)
        {
            if (!factory.IsSupported(tag)) continue;
            found++;
            var checker = factory.CreateSpellChecker(tag);
            for (int from = 0; from < words.Count; from += BlockSize)
            {
                var block = words.GetRange(from, Math.Min(BlockSize, words.Count - from));
                var starts = new int[block.Count];
                var text = new StringBuilder();
                for (int i = 0; i < block.Count; ++i)
                {
                    starts[i] = text.Length;
                    text.Append(block[i]).Append(".\n");
                }
                var wrong = new HashSet<int>();
                var errors = checker.Check(text.ToString());
                IntPtr error;
                while (errors.Next(out error) == 0)
                {
                    int at = Array.BinarySearch(starts, StartIndex(error));
                    wrong.Add(at >= 0 ? at : ~at - 1);
                    Marshal.Release(error);
                }
                Marshal.ReleaseComObject(errors);
                for (int i = 0; i < block.Count; ++i)
                    if (!wrong.Contains(i)) valid.Add(block[i]);
            }
        }
        if (found == 0) throw new Exception("no dictionary for " + string.Join(", ", tags));
        return valid;
    }

    static string Title(string w) { return char.ToUpper(w[0], CultureInfo.InvariantCulture) + w.Substring(1); }

    // Comments often spell umlauts as ae/oe/ue.
    static string Umlaut(string w) { return w.Replace("ae", "\u00e4").Replace("oe", "\u00f6").Replace("ue", "\u00fc"); }

    static bool Any(HashSet<string> valid, string[] forms)
    {
        foreach (var f in forms) if (valid.Contains(f)) return true;
        return false;
    }

    // No all-capitals form: the checker takes that for an abbreviation and accepts it.
    static string[] EnglishForms(string w) { return new[] { w, Title(w) }; }
    static string[] GermanForms(string w) { return new[] { w, Title(w), Umlaut(w), Title(Umlaut(w)) }; }

    public static List<string> German(string[] words)
    {
        var forms = new List<string>();
        foreach (var w in words) forms.AddRange(EnglishForms(w));
        var english = Valid(new[] { "en-GB", "en-AU" }, forms);

        var rest = new List<string>();
        foreach (var w in words) if (!Any(english, EnglishForms(w))) rest.Add(w);

        forms.Clear();
        foreach (var w in rest) forms.AddRange(GermanForms(w));
        var german = Valid(new[] { "de-DE", "de-CH" }, forms);

        var result = new List<string>();
        foreach (var w in rest) if (Any(german, GermanForms(w))) result.Add(w);
        return result;
    }
}
'@
$words = [IO.File]::ReadAllLines($InFile, [Text.Encoding]::UTF8)
[IO.File]::WriteAllLines($OutFile, [WordCheck]::German($words), (New-Object Text.UTF8Encoding $false))
