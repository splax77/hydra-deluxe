public struct SongHash : IEquatable<SongHash>
{
	private const int length = 16;

	private unsafe fixed byte checksum[16];

	public unsafe void SetData(byte[] src)
	{
		fixed (byte* value = checksum)
		{
			IntPtr destination = new IntPtr(value);
			Marshal.Copy(src, 0, destination, 16);
		}
	}

	public unsafe override string ToString()
	{
		Span<char> span = stackalloc char[32];
		for (int i = 0; i < 16; i++)
		{
			int num = i * 2;
			ref char reference = ref span[num];
			ref char reference2 = ref span[num + 1];
			(char, char) tuple = StringUtils.ByteToHexChars(checksum[i]);
			reference = tuple.Item1;
			reference2 = tuple.Item2;
		}
		return new string(span);
	}

	public void ComputeHash(byte[] data)
	{
		using MD5 mD = MD5.Create();
		SetData(mD.ComputeHash(data));
	}

		public static char GetHexValue(int c)
		{
			if (c >= 10)
			{
				return (char)(c - 10 + 65);
			}
			return (char)(c + 48);
		}

		public static (char, char) ByteToHexChars(byte b)
		{
			return (GetHexValue(b >> 4), GetHexValue(b & 0xF));
		}
