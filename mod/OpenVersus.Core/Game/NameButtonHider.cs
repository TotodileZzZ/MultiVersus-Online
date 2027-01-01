using Microsoft.Extensions.Logging;

namespace OpenVersus.Game;

/// <summary>
/// Hides the profile screen's "Change Name" button (the menus pak's OVS_ChangeName on WBP_CareerScreenWidget), which opens
/// OpenVersus's website: this server names players after their Steam profile. Ticked by <see cref="ServerStatusPanel"/> on
/// the game thread; the button is looked for only on the profile screen, until it is hidden, each time the screen opens.
/// Anything missing leaves the button as it is and is logged once.
/// </summary>
internal sealed class NameButtonHider(ObjectFinder finder, GameImage image, ILogger log, Func<string, nint> loadClass)
{
    public const string ProfileScreen = "ScreenId.Frontend.Events";
    private const string WidgetClassPath = "/Game/Panda_Main/Frontend/WBP_CareerScreenWidget.WBP_CareerScreenWidget_C";
    private const string ButtonName = "OVS_ChangeName";
    private const byte Collapsed = 1;
    private const int MaxWidgets = 64;
    // Looks per visit to the screen: its widget may be a moment behind the screen's name.
    private const int MaxLooks = 10;

    private readonly SceneEngine _engine = new(finder, image, log, "NameButton");
    private GameFunction? _getWidgets, _setVisibility;
    private bool _prepared, _hidden;
    private int _looks;

    /// <summary>One update: <paramref name="context"/> is the frontend's state widget (0 off the frontend).</summary>
    public void Tick(string screenId, nint context)
    {
        if (context == 0)
        {
            return;
        }

        // The first lookup of a function walks the object array: done on the first menu, not as the profile opens.
        if (!_prepared)
        {
            _prepared = true;
            _getWidgets = Reflection.Find(finder, image, "WidgetBlueprintLibrary", "GetAllWidgetsOfClass");
            _setVisibility = Reflection.Find(finder, image, "Widget", "SetVisibility");
        }

        if (screenId != ProfileScreen)
        {
            _hidden = false;
            _looks = 0;
            return;
        }

        if (_hidden || _looks >= MaxLooks)
        {
            return;
        }

        _looks++;
        if (_getWidgets?.Signature.Reflected == null || _setVisibility?.Signature.Reflected == null)
        {
            _engine.LogOnce("functions", "GetAllWidgetsOfClass or SetVisibility is missing: the button stays");
            return;
        }

        nint widgetClass = loadClass(WidgetClassPath);
        if (widgetClass == 0)
        {
            _engine.LogOnce("class", $"{WidgetClassPath} did not load: the button stays");
            return;
        }

        var found = _engine.Call(_getWidgets, context, ("WorldContextObject", context), ("WidgetClass", widgetClass), ("TopLevelOnly", false)).Read<WidgetArray>("FoundWidgets");
        for (int i = 0; found.Data != 0 && i < Math.Min(found.Count, MaxWidgets); i++)
        {
            nint widget = SceneEngine.Read<nint>(found.Data + i * nint.Size);
            nint button = widget != 0 && finder.IsLive(widget) ? _engine.CachedProperty(widget, ButtonName) : 0;
            if (button != 0 && finder.IsLive(button) && _engine.IsA(button, "Widget"))
            {
                _engine.Call(_setVisibility, button, ("InVisibility", Collapsed));
                _hidden = true;
            }
        }

        if (_hidden)
        {
            _engine.LogOnce("hidden", "the profile's Change Name button is hidden");
        }
        else if (_looks == MaxLooks)
        {
            _engine.LogOnce("missing", $"no {ButtonName} button found ({found.Count} profile widgets)");
        }
    }

    // TArray<UUserWidget*>.
    private readonly record struct WidgetArray(nint Data, int Count, int Max);
}
