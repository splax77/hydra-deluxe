	[MethodImpl(MethodImplOptions.InternalCall)]
	[NativeMethod("SetSeed")]
	[StaticAccessor("GetScriptingRand()", StaticAccessorType.Dot)]
	public static extern void InitState(int seed);

	[MethodImpl(MethodImplOptions.InternalCall)]
	[FreeFunction]
	public static extern float Range(float minInclusive, float maxInclusive);

	public static int Range(int minInclusive, int maxExclusive)
	{
		return RandomRangeInt(minInclusive, maxExclusive);
	}

	[MethodImpl(MethodImplOptions.InternalCall)]
	[FreeFunction]
	private static extern int RandomRangeInt(int minInclusive, int maxExclusive);
