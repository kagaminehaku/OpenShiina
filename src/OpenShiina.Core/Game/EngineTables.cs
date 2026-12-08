// The opcode tables the C++ engine reads (Data/ScnOps, as tools/ScnTools opscan wrote them), kept
// in the players' program and written where the engine's data goes.

using System.IO;
using System.Reflection;

namespace OpenShiina.Game;

public static class EngineTables
{
    /// <summary>Writes every table into <paramref name="folder"/> (a file already the same is left as it is).</summary>
    public static void Write(string folder)
    {
        Directory.CreateDirectory(folder);
        var assembly = Assembly.GetExecutingAssembly();
        const string prefix = "OpenShiina.ScnOps.";
        foreach (string name in assembly.GetManifestResourceNames().Where(n => n.StartsWith(prefix, StringComparison.Ordinal)))
        {
            using var stream = assembly.GetManifestResourceStream(name)!;
            using var bytes = new MemoryStream();
            stream.CopyTo(bytes);
            string path = Path.Combine(folder, name[prefix.Length..]);
            byte[] data = bytes.ToArray();
            if (!File.Exists(path) || !File.ReadAllBytes(path).AsSpan().SequenceEqual(data))
                File.WriteAllBytes(path, data);
        }
    }
}
