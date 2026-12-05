// DredMod: add procedurally generated sprites (build/art/atlas.json) to data.win as a new texture page.
// Usage: UndertaleModCli load data.win -s add_sprites.csx -o out.win   (env DREDMOD_ATLAS, DREDMOD_IDS)
using System.IO;
using System.Linq;
using Newtonsoft.Json.Linq;
using UndertaleModLib.Util;

string atlasJson = Environment.GetEnvironmentVariable("DREDMOD_ATLAS");
string idsOut = Environment.GetEnvironmentVariable("DREDMOD_IDS");
var man = JObject.Parse(File.ReadAllText(atlasJson));

var tex = new UndertaleEmbeddedTexture();
tex.Name = new UndertaleString("Texture " + Data.EmbeddedTextures.Count);
tex.TextureData.Image = GMImage.FromPng(File.ReadAllBytes((string)man["page"]));
Data.EmbeddedTextures.Add(tex);

var ids = new List<string>();
foreach (var s in man["sprites"])
{
    string name = (string)s["name"];
    if (Data.Sprites.ByName(name) != null) throw new Exception("sprite already exists: " + name);
    var tmpl = Data.Sprites.ByName((string)s["template"]);
    var spr = new UndertaleSprite();
    spr.Name = Data.Strings.MakeString(name);
    spr.Width = (uint)(int)s["w"]; spr.Height = (uint)(int)s["h"];
    spr.OriginX = (int)s["ox"]; spr.OriginY = (int)s["oy"];
    spr.MarginLeft = 0; spr.MarginTop = 0;
    spr.MarginRight = (int)spr.Width - 1; spr.MarginBottom = (int)spr.Height - 1;
    if (tmpl != null)
    {
        spr.Transparent = tmpl.Transparent; spr.Smooth = tmpl.Smooth; spr.Preload = tmpl.Preload;
        spr.BBoxMode = tmpl.BBoxMode; spr.SepMasks = tmpl.SepMasks;
        // identical hitbox to the vanilla sprite we replace (same size): copy bbox + masks
        if (tmpl.Width == spr.Width && tmpl.Height == spr.Height)
        {
            spr.MarginLeft = tmpl.MarginLeft; spr.MarginRight = tmpl.MarginRight;
            spr.MarginTop = tmpl.MarginTop; spr.MarginBottom = tmpl.MarginBottom;
        }
    }
    foreach (var f in s["frames"])
    {
        var r = f.ToObject<int[]>();
        var item = new UndertaleTexturePageItem();
        item.Name = new UndertaleString("PageItem " + Data.TexturePageItems.Count);
        item.SourceX = (ushort)r[0]; item.SourceY = (ushort)r[1];
        item.SourceWidth = (ushort)r[2]; item.SourceHeight = (ushort)r[3];
        item.TargetX = 0; item.TargetY = 0;
        item.TargetWidth = (ushort)r[2]; item.TargetHeight = (ushort)r[3];
        item.BoundingWidth = (ushort)spr.Width; item.BoundingHeight = (ushort)spr.Height;
        item.TexturePage = tex;
        Data.TexturePageItems.Add(item);
        spr.Textures.Add(new UndertaleSprite.TextureEntry() { Texture = item });
        var mask = spr.NewMaskEntry(Data);
        if (tmpl != null && tmpl.Width == spr.Width && tmpl.Height == spr.Height && tmpl.CollisionMasks.Count > 0)
        {
            var src = tmpl.CollisionMasks[Math.Min(spr.CollisionMasks.Count, tmpl.CollisionMasks.Count - 1)].Data;
            Array.Copy(src, mask.Data, Math.Min(src.Length, mask.Data.Length));
        }
        spr.CollisionMasks.Add(mask);
    }
    Data.Sprites.Add(spr);
    ids.Add(name + "=" + Data.Sprites.IndexOf(spr));
}
File.WriteAllText(idsOut, string.Join("\n", ids) + "\n");
Console.WriteLine("DredMod: added " + ids.Count + " sprites: " + string.Join(", ", ids));
