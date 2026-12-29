// EFEITOS DO JOGO (explosão, fogo do pavio e poeira de rocha), desenhados aqui em código e gravados no formato do Effekseer.
//   dotnet run --project tools/efeitos -p:EffekseerCore=<Effekseer>/Dev/Editor/EffekseerCore -- cpp/data/efeitos
// Desenhos originais: nada dos exemplos do Effekseer. 60 quadros = 1 s; medidas em metros.
using System; using System.IO; using Effekseer; using Effekseer.Data;
static class Programa {
  static string pasta;
  static void F(Effekseer.Data.Value.FloatWithRandom v, float a, float b) { v.SetMin(a); v.SetMax(b); v.SetMin(a); }
  static void V(Effekseer.Data.Value.Vector3DWithRandom v, float x0, float x1, float y0, float y1, float z0, float z1) { F(v.X, x0, x1); F(v.Y, y0, y1); F(v.Z, z0, z1); }
  static Effekseer.Data.Value.Gradient.ColorMarker C(float p, float r, float g, float b, float i = 1) => new() { Position = p, ColorR = r, ColorG = g, ColorB = b, Intensity = i };
  static Effekseer.Data.Value.Gradient.AlphaMarker A(float p, float a) => new() { Position = p, Alpha = a };
  static void Cor(Node n, Effekseer.Data.Value.Gradient.ColorMarker[] c, params Effekseer.Data.Value.Gradient.AlphaMarker[] a) {
    n.DrawingValues.ColorAll.Type.SetValue(StandardColorType.Gradient); n.DrawingValues.ColorAll.Gradient.SetValue(new Effekseer.Data.Value.Gradient.State { ColorMarkers = c, AlphaMarkers = a });
  }
  /// Placas que olham para a câmera. n = 0: nasce sem parar. vida e intervalo em quadros.
  static Node Placas(string nome, string tex, bool soma, int n, int vida0, int vida1, float intervalo, float raio, float tam0, float tam1, float cresce) {
    var p = Core.Root.AddChild(); p.Name.SetValue(nome); var c = p.CommonValues;
    if (n == 0) c.MaxGeneration.Infinite.SetValue(true); else c.MaxGeneration.Value.SetValue(n);
    c.Life.SetMax(vida1); c.Life.SetMin(vida0); F(c.GenerationTime, intervalo, intervalo);
    c.LocationEffectType.SetValue(TranslationParentEffectType.WhenCreating); c.RotationEffectType.SetValue(ParentEffectType.WhenCreating); c.ScaleEffectType.SetValue(ParentEffectType.WhenCreating);
    p.GenerationLocationValues.Type.SetValue(GenerationLocationValues.ParameterType.Sphere); var e = p.GenerationLocationValues.Sphere; F(e.Radius, 0, raio); F(e.RotationX, 0, 360); F(e.RotationY, 0, 360);
    var r = p.RendererCommonValues; r.ColorTexture.SetAbsolutePath(Path.Combine(pasta, tex)); r.AlphaBlend.SetValue(soma ? AlphaBlendType.Add : AlphaBlendType.Blend); r.ZWrite.SetValue(false); r.ZTest.SetValue(true);
    p.DrawingValues.Type.SetValue(RendererValues.ParamaterType.Sprite); p.DrawingValues.Sprite.Billboard.SetValue(Effekseer.Data.RendererValues.BillboardType.RotatedBillboard);
    p.RotationValues.Type.SetValue(RotationValues.ParamaterType.PVA); F(p.RotationValues.PVA.Rotation.Z, 0, 360); F(p.RotationValues.PVA.Velocity.Z, -0.7f, 0.7f);
    p.ScalingValues.Type.SetValue(ScaleValues.ParamaterType.SinglePVA); F(p.ScalingValues.SinglePVA.Scale, tam0, tam1); F(p.ScalingValues.SinglePVA.Velocity, cresce * 0.8f, cresce * 1.2f); F(p.ScalingValues.SinglePVA.Acceleration, -cresce / vida1 * 0.7f, -cresce / vida1 * 0.7f);
    p.LocationValues.Type.SetValue(LocationValues.ParamaterType.PVA); return p;
  }
  static void Grava(string nome) {
    var e = new Effekseer.Binary.Exporter(); var d = e.Export(Core.Root); File.WriteAllBytes(Path.Combine(pasta, nome + ".efk"), d);
    Console.WriteLine($"{nome}.efk: {d.Length} bytes, texturas: {string.Join(", ", e.UsedTextures)}");
  }
  static void Novo() { Core.New(); while (Core.Root.Children.Count > 0) Core.Root.RemoveChild(Core.Root.Children[0]); Core.Root.SetFullPath(Path.Combine(pasta, "x.efkefc")); }

  static void Explosao() {
    Novo();
    var cl = Placas("clarao", "brasa.png", true, 1, 7, 7, 1, 0, 9, 9, 0.35f); Cor(cl, new[] { C(0, 1, .93f, .72f, 1.4f), C(1, 1, .55f, .2f) }, A(0, 1), A(1, 0));
    var bola = Placas("bola de fogo", "fumaca.png", true, 20, 20, 42, 0.25f, 0.55f, 1.0f, 1.9f, 0.075f);
    V(bola.LocationValues.PVA.Velocity, -.075f, .075f, .01f, .12f, -.075f, .075f); V(bola.LocationValues.PVA.Acceleration, 0, 0, .0006f, .0012f, 0, 0);
    Cor(bola, new[] { C(0, 1, .90f, .55f, 1.3f), C(.25f, 1, .55f, .14f, 1.1f), C(.65f, .72f, .20f, .05f), C(1, .16f, .06f, .04f) }, A(0, .95f), A(.45f, .75f), A(1, 0));
    var fumo = Placas("fumaca", "fumaca.png", false, 22, 170, 270, 1.6f, 0.8f, 1.5f, 2.7f, 0.026f);
    V(fumo.LocationValues.PVA.Velocity, -.018f, .018f, .028f, .062f, -.018f, .018f); F(fumo.CommonValues.GenerationTimeOffset, 5, 5);
    Cor(fumo, new[] { C(0, .22f, .15f, .11f), C(.2f, .13f, .125f, .12f), C(1, .30f, .30f, .31f) }, A(0, 0), A(.08f, .85f), A(.45f, .62f), A(1, 0));
    var brasa = Placas("faiscas", "brasa.png", true, 34, 28, 75, 0.06f, 0.3f, .09f, .17f, -.0006f);
    V(brasa.LocationValues.PVA.Velocity, -.16f, .16f, .05f, .26f, -.16f, .16f); V(brasa.LocationValues.PVA.Acceleration, 0, 0, -.0044f, -.0036f, 0, 0);
    Cor(brasa, new[] { C(0, 1, .92f, .62f, 1.6f), C(.4f, 1, .55f, .14f, 1.3f), C(1, .8f, .15f, .03f) }, A(0, 1), A(.7f, .9f), A(1, 0));
    var pe = Placas("poeira do chao", "fumaca.png", false, 14, 45, 80, 0.2f, 0.4f, .8f, 1.3f, .034f);
    V(pe.LocationValues.PVA.Velocity, -.13f, .13f, .002f, .016f, -.13f, .13f); V(pe.LocationValues.PVA.Acceleration, 0, 0, 0, 0, 0, 0);
    Cor(pe, new[] { C(0, .56f, .47f, .37f), C(1, .62f, .56f, .48f) }, A(0, .5f), A(1, 0));
    Grava("explosao");
  }
  static void Fogo() { // pavio do tambor: chama curta e fumaça preta, sem fim (o jogo para)
    Novo();
    var ch = Placas("chama", "fumaca.png", true, 0, 16, 30, 2.2f, .17f, .32f, .55f, -.006f);
    V(ch.LocationValues.PVA.Velocity, -.004f, .004f, .022f, .044f, -.004f, .004f);
    Cor(ch, new[] { C(0, 1, .82f, .38f, 1.2f), C(.4f, 1, .46f, .10f), C(1, .6f, .12f, .03f) }, A(0, 0), A(.15f, .9f), A(1, 0));
    var fu = Placas("fumaca", "fumaca.png", false, 0, 55, 95, 8, .12f, .30f, .50f, .012f);
    V(fu.LocationValues.PVA.Velocity, -.005f, .009f, .024f, .040f, -.005f, .009f);
    Cor(fu, new[] { C(0, .10f, .09f, .08f), C(1, .26f, .26f, .27f) }, A(0, 0), A(.2f, .55f), A(1, 0));
    var br = Placas("brasas", "brasa.png", true, 0, 20, 45, 7, .15f, .035f, .06f, 0);
    V(br.LocationValues.PVA.Velocity, -.012f, .012f, .035f, .07f, -.012f, .012f); Cor(br, new[] { C(0, 1, .75f, .3f, 1.4f), C(1, 1, .3f, .05f) }, A(0, 1), A(1, 0));
    Grava("fogo");
  }
  static void Rocha() { // golpe de picareta e desmonte: terra que espirra e pó claro
    Novo();
    var po = Placas("po", "fumaca.png", false, 9, 35, 70, .4f, .35f, .45f, .9f, .022f);
    V(po.LocationValues.PVA.Velocity, -.03f, .03f, .004f, .04f, -.03f, .03f); Cor(po, new[] { C(0, .60f, .48f, .37f), C(1, .70f, .62f, .53f) }, A(0, .55f), A(1, 0));
    var pe = Placas("pedrinhas", "pedra.png", false, 16, 28, 50, .05f, .2f, .05f, .13f, 0);
    V(pe.LocationValues.PVA.Velocity, -.06f, .06f, .03f, .12f, -.06f, .06f); V(pe.LocationValues.PVA.Acceleration, 0, 0, -.0044f, -.0038f, 0, 0); F(pe.RotationValues.PVA.Velocity.Z, -9, 9);
    Cor(pe, new[] { C(0, .52f, .44f, .37f), C(1, .42f, .36f, .31f) }, A(0, 1), A(.85f, 1), A(1, 0));
    Grava("rocha");
  }
  static void Main(string[] a) { pasta = Path.GetFullPath(a[0]); System.Globalization.CultureInfo.CurrentCulture = System.Globalization.CultureInfo.InvariantCulture; Core.Initialize(); Explosao(); Fogo(); Rocha(); }
}
