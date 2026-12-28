# Saiko T1 · Weather

This KDE Plasma 6 panel widget appears next to the clock in a new Saiko T1 layout. Choose a city the first time you open it. Each widget you add manually remembers its own city. The panel created by the theme saves its selection in `saiko-t1/weather.ini` in your KDE configuration directory.

If the KDE weather widget already uses Open-Meteo, Saiko T1 displays its forecast in the popup. Set the city and refresh interval in the KDE widget. If KDE shows a temperature but cannot identify the weather icon, the panel uses the icon from the same forecast. In that case the forecast may refresh while the popup is closed. A thermometer appears next to the temperature until weather conditions are known. Switching away from the theme restores KDE’s original icon and popup. Other providers continue to work as before.

[Open-Meteo](https://open-meteo.com/) handles city search and forecasts. The widget sends the city name when you click Search or press Enter. Forecasts use the selected city’s coordinates. The widget does not detect your location automatically. Daily percentages show the mean probability of precipitation. The Hourly tab shows the probability for each hour. All times are local to the city.

## Verification

The screenshots show an isolated Plasma AppletPopup using an Open-Meteo response for Moscow. The test supplied the background. On a panel, Plasma draws it.

[Dark](Dark.png) · [Light](Light.png) · [Hourly](Hourly.png) · [Details](Details.png)

```sh
node saikot1/test_weather.cjs
node saikot1/test_layout.cjs
python3 -B -m unittest saikot1.test_panels saikot1.motion.test_motion
```
