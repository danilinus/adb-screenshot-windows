// Рисует значки области уведомлений для светлой и тёмной панели задач.
using System.Globalization;
using System.IO;
using System.Windows;
using System.Windows.Media;
using System.Windows.Media.Imaging;

var root = new DirectoryInfo(AppContext.BaseDirectory);
while (root is not null && !Directory.Exists(Path.Combine(root.FullName, "res", "tray"))) root = root.Parent;
var folder = Path.Combine(root!.FullName, "res", "tray");
Directory.CreateDirectory(folder);

int[] sizes = [16, 20, 24, 32, 40, 48];
// Имя файла — по теме, для которой значок: на тёмной панели задач он белый.
(string Theme, Color Color)[] themes = [("Dark", Colors.White), ("Light", Color.FromRgb(27, 27, 27))];
foreach (var kind in new[] { "FramedLetters", "FramedPhone", "Letters", "Camera" })
    foreach (var (theme, color) in themes)
    {
        var images = sizes.Select(size => Render(kind, color, size)).ToList();
        SaveIco(Path.Combine(folder, $"{kind}.{theme}.ico"), images);
        File.WriteAllBytes(Path.Combine(folder, $"{kind}.{theme}.png"), Render(kind, color, 64));
    }
Console.WriteLine(folder);

// Всё рисуется в квадрате 16×16 и повторяет значки macOS-версии.
static byte[] Render(string kind, Color color, int size)
{
    var brush = new SolidColorBrush(color);
    var pen = new Pen(brush, 1.3) { StartLineCap = PenLineCap.Round, EndLineCap = PenLineCap.Round, LineJoin = PenLineJoin.Round };
    var visual = new DrawingVisual();
    using (var dc = visual.RenderOpen())
    {
        dc.PushTransform(new ScaleTransform(size / 16.0, size / 16.0));
        void Frame()
        {
            foreach (var (x, y, dx, dy) in new[] { (0.8, 0.8, 1, 1), (15.2, 0.8, -1, 1), (0.8, 15.2, 1, -1), (15.2, 15.2, -1, -1) })
            {
                var figure = new PathFigure { StartPoint = new Point(x + dx * 3.6, y) };
                figure.Segments.Add(new PolyLineSegment([new Point(x, y), new Point(x, y + dy * 3.6)], true));
                dc.DrawGeometry(null, pen, new PathGeometry([figure]));
            }
        }
        // Буквы растягиваются на всю отведённую область: в маленьком значке так читаемее.
        void Letters(double width, double height)
        {
            var text = new FormattedText("ADB", CultureInfo.InvariantCulture, FlowDirection.LeftToRight,
                new Typeface(new FontFamily("Segoe UI"), FontStyles.Normal, FontWeights.Bold, FontStretches.Normal), 20, brush, 1);
            var letters = text.BuildGeometry(new Point(0, 0));
            var box = letters.Bounds;
            var transform = new TransformGroup();
            transform.Children.Add(new TranslateTransform(-box.X, -box.Y));
            transform.Children.Add(new ScaleTransform(width / box.Width, height / box.Height));
            transform.Children.Add(new TranslateTransform(8 - width / 2, 8 - height / 2));
            dc.PushTransform(transform);
            dc.DrawGeometry(brush, null, letters);
            dc.Pop();
        }
        switch (kind)
        {
            case "FramedLetters":
                Frame();
                Letters(11.6, 5.4);
                break;
            case "FramedPhone":
                Frame();
                dc.DrawRoundedRectangle(null, pen, new Rect(5.3, 3.6, 5.4, 8.8), 1.3, 1.3);
                dc.DrawRoundedRectangle(brush, null, new Rect(7, 9.9, 2, 1), 0.45, 0.45);
                break;
            case "Letters":
                Letters(15.6, 8.4);
                break;
            case "Camera":
                Frame();
                dc.DrawRoundedRectangle(null, pen, new Rect(4, 5.8, 8, 5.8), 1.2, 1.2);
                dc.DrawRoundedRectangle(brush, null, new Rect(6.2, 4.3, 3.6, 2), 0.6, 0.6);
                dc.DrawEllipse(brush, null, new Point(8, 8.7), 1.5, 1.5);
                break;
        }
    }
    var bitmap = new RenderTargetBitmap(size, size, 96, 96, PixelFormats.Pbgra32);
    bitmap.Render(visual);
    var encoder = new PngBitmapEncoder();
    encoder.Frames.Add(BitmapFrame.Create(bitmap));
    using var memory = new MemoryStream();
    encoder.Save(memory);
    return memory.ToArray();
}

void SaveIco(string path, List<byte[]> images)
{
    using var w = new BinaryWriter(File.Create(path));
    w.Write((ushort)0);
    w.Write((ushort)1);
    w.Write((ushort)images.Count);
    var offset = 6 + 16 * images.Count;
    for (var i = 0; i < images.Count; i++)
    {
        w.Write((byte)sizes[i]);
        w.Write((byte)sizes[i]);
        w.Write((ushort)0);
        w.Write((ushort)1);
        w.Write((ushort)32);
        w.Write(images[i].Length);
        w.Write(offset);
        offset += images[i].Length;
    }
    foreach (var image in images) w.Write(image);
}
