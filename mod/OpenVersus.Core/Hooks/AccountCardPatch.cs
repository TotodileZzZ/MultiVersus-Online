using OpenVersus.Memory;

namespace OpenVersus.Hooks;

/// <summary>
/// Leaves the "account progression" card out of the home screen's panel: every account here is at the last level. The game
/// lists the battle pass, then the Fighter Road while that feature is on (nothing once it is complete), else the account
/// level. The jump taken with the feature off goes to the end of the function, where a complete Fighter Road already goes.
/// </summary>
public static class AccountCardPatch
{
    // je +A7 (the account card) becomes je +135 (the function's end), after mov, call and test.
    private const int Site = 10;
    private static readonly byte[] s_expected = [0x0F, 0x84, 0xA7, 0x00, 0x00, 0x00];
    private static readonly byte[] s_toEnd = [0x0F, 0x84, 0x35, 0x01, 0x00, 0x00];

    /// <summary>Redirects the jump. False when the pattern is missing; throws a <see cref="PatchException"/> on other bytes.</summary>
    public static bool Apply(HookContext c)
    {
        c.Log.Info("==AccountCard==");
        var hit = c.Patterns.Find("AccountCard");
        if (!hit.Found)
        {
            return false;
        }

        nint site = hit.Address + Site;
        CodeWriter.WriteIf(site, s_expected, s_toEnd, code: true);
        c.Log.Success($"AccountCard patched at 0x{site:X}");
        return true;
    }
}
