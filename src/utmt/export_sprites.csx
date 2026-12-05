// Export frames of the sprites named in env DREDMOD_EXPORT (comma separated) to DREDMOD_EXPORT_DIR/<name>_<n>.png
using System.IO;
using UndertaleModLib.Util;
string dir = Environment.GetEnvironmentVariable("DREDMOD_EXPORT_DIR");
using (var tw = new TextureWorker())
foreach (var name in Environment.GetEnvironmentVariable("DREDMOD_EXPORT").Split(','))
{
    var spr = Data.Sprites.ByName(name);
    if (spr == null) { Console.WriteLine("DredMod: missing " + name); continue; }
    for (int i = 0; i < spr.Textures.Count; i++)
        if (spr.Textures[i]?.Texture != null) tw.ExportAsPNG(spr.Textures[i].Texture, Path.Combine(dir, name + "_" + i + ".png"), null, true);
    Console.WriteLine("DredMod: " + name + " " + spr.Textures.Count + " frames " + spr.Width + "x" + spr.Height + " origin " + spr.OriginX + "," + spr.OriginY);
}
