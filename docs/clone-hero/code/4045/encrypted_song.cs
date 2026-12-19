	public SongEntry(string ʿʻʴʳʶʵʾʸʶʻʹ)
	{
		FileAttributes attributes = File.GetAttributes(ʿʻʴʳʶʵʾʸʶʻʹ);
		isEnc = !attributes.HasFlag(FileAttributes.Directory) && ʿʻʴʳʶʵʾʸʶʻʹ.EndsWith(".sng");

	public void ˁʿʹʶʽʲʺʻˁʼʸ()
	{
		if (containers.TryGetValue(folderPath, out var value))
		{
			value.Dispose();
			containers.Remove(folderPath);
		}
		songEnc = new ʷʸʾʳˁˀʳʵʻʺʾ(folderPath);

	public ʷʸʾʳˁˀʳʵʻʺʾ(string ˁʷˁʲʺʴʲʴʺʴʵ)
	{
		try
		{
			ʻʵʳʸʴʺˁˀʵʿʴ = MemoryMappedFile.CreateFromFile(File.OpenRead(ˁʷˁʲʺʴʲʴʺʴʵ), null, 0L, MemoryMappedFileAccess.Read, HandleInheritability.None, leaveOpen: false);
			using MemoryMappedViewAccessor memoryMappedViewAccessor = ʻʵʳʸʴʺˁˀʵʿʴ.CreateViewAccessor(0L, 0L, MemoryMappedFileAccess.Read);
			long num = 0L;
			ulong ʹʼʼˀʷʽʵʹʶʶʼ = ˁʾʴʳʴʿʸˁʶʼʾ.ʾʴʻʻˁʽʻʲʶʼʾ(memoryMappedViewAccessor.ReadUInt64(num));
			num += Unsafe.SizeOf<ulong>();
			ulong num2 = ˀʴʽʾʸʻʻˁʶʺʶ.ʷʹʴʳʾʹʳʼˁʴʵ(memoryMappedViewAccessor.ReadUInt64(num), ʹʼʼˀʷʽʵʹʶʶʼ);
			num += Unsafe.SizeOf<ulong>();
			ʿˀʺʷʼʾʳˀʹʳˁ = new ʽʼʲʴʲˀʸʻʸʲʹ();
			byte[] array = new byte[num2];
			ʿʷʽʻʸʾʲʼʾʲʼ(memoryMappedViewAccessor, array, (uint)num2, ref num);
			array = ʲʲʹʻʿʳʿʻʼʴʾ.ʺʼʳʵʻʺʻʿʹʵʻ(array);
			int ʻʴʲʳʴʽʹʸʵʸʼ = 0;
			ˁʳʵʻʺʴʹʲʵʴʾ = array.ʶˁˀʲʳʷʻʵʲʲʵ(ref ʻʴʲʳʴʽʹʸʵʸʼ);
			if (ˁʳʵʻʺʴʹʲʵʴʾ == 20210228)
			{
				ʿˀʺʷʼʾʳˀʹʳˁ.ʼˀʸʳʵˁʵʽˀʿʴ(array, ref ʻʴʲʳʴʽʹʸʵʸʼ);
				long num3 = array.ʼʹʿʽʿʲʾʻʿˀʿ(ref ʻʴʲʳʴʽʹʸʵʸʼ);

	public void ʼˀʸʳʵˁʵʽˀʿʴ(byte[] ʽʽʿʿʾʲʵʽʼʷˀ, ref int ʻʴʲʳʴʽʹʸʵʸʼ)
	{
		ʳˀˁʳʻʾˁʷʻʶʿ = ʽʴʺʲʴʲʼʻˁʵʴ(ʽʽʿʿʾʲʵʽʼʷˀ, ref ʻʴʲʳʴʽʹʸʵʸʼ);
		ʾʴʸʻʻʻʾʼʺʾʽ = ʽʴʺʲʴʲʼʻˁʵʴ(ʽʽʿʿʾʲʵʽʼʷˀ, ref ʻʴʲʳʴʽʹʸʵʸʼ);
		ˁʵʳʹˁʴˀˀʽʶʼ = ʽʴʺʲʴʲʼʻˁʵʴ(ʽʽʿʿʾʲʵʽʼʷˀ, ref ʻʴʲʳʴʽʹʸʵʸʼ);
		ʹʺʺʲʳʸʺʶʽˁʴ = ʽʴʺʲʴʲʼʻˁʵʴ(ʽʽʿʿʾʲʵʽʼʷˀ, ref ʻʴʲʳʴʽʹʸʵʸʼ);
		ʴˀʲʽʳʾʺʶʴʶʳ = ʽʴʺʲʴʲʼʻˁʵʴ(ʽʽʿʿʾʲʵʽʼʷˀ, ref ʻʴʲʳʴʽʹʸʵʸʼ);
		ʿˁʳʿʷˁʷʼʳʻʻ = ʽʴʺʲʴʲʼʻˁʵʴ(ʽʽʿʿʾʲʵʽʼʷˀ, ref ʻʴʲʳʴʽʹʸʵʸʼ);
		ʴˁʼʲʼʻʺʸʼʽˁ = ʽʴʺʲʴʲʼʻˁʵʴ(ʽʽʿʿʾʲʵʽʼʷˀ, ref ʻʴʲʳʴʽʹʸʵʸʼ);
		ˀʳʴʺʵʵʸʵʽˁʼ = ʽʴʺʲʴʲʼʻˁʵʴ(ʽʽʿʿʾʲʵʽʼʷˀ, ref ʻʴʲʳʴʽʹʸʵʸʼ);
		ˁʳˀʹʼʷʹʷʹʵʵ = ʽʽʿʿʾʲʵʽʼʷˀ.ʸʴʺˀʻˀˀʾʴʹʶ(ref ʻʴʲʳʴʽʹʸʵʸʼ);
		ˁʳʽʿˀʲʽʵʾʹʴ = ʽʽʿʿʾʲʵʽʼʷˀ.ʸʴʺˀʻˀˀʾʴʹʶ(ref ʻʴʲʳʴʽʹʸʵʸʼ);
		ʹʺˁʵʷʻʴʼʴˀʷ = ʽʽʿʿʾʲʵʽʼʷˀ.ʸʴʺˀʻˀˀʾʴʹʶ(ref ʻʴʲʳʴʽʹʸʵʸʼ);
		ʳˁʽʼˀʶʴʻʲʳʸ = ʽʽʿʿʾʲʵʽʼʷˀ.ʸʴʺˀʻˀˀʾʴʹʶ(ref ʻʴʲʳʴʽʹʸʵʸʼ);
		ʻʳʲˀʹʶʸˀʽʷʼ = ʽʽʿʿʾʲʵʽʼʷˀ.ʸʴʺˀʻˀˀʾʴʹʶ(ref ʻʴʲʳʴʽʹʸʵʸʼ);
		ʽʼʺʽʸʶʷʶˁʾˁ = ʽʽʿʿʾʲʵʽʼʷˀ.ʸʴʺˀʻˀˀʾʴʹʶ(ref ʻʴʲʳʴʽʹʸʵʸʼ);
		ʲʶʹʾˀʳˀʵʴʲʸ = ʽʽʿʿʾʲʵʽʼʷˀ.ʸʴʺˀʻˀˀʾʴʹʶ(ref ʻʴʲʳʴʽʹʸʵʸʼ);
		ʿʿʲʵʾʴˁʽʹʸʻ = ʽʽʿʿʾʲʵʽʼʷˀ.ʸʴʺˀʻˀˀʾʴʹʶ(ref ʻʴʲʳʴʽʹʸʵʸʼ);
		ʳˀʿʶʳʷʻʶʼʺʷ = ʽʽʿʿʾʲʵʽʼʷˀ.ʸʴʺˀʻˀˀʾʴʹʶ(ref ʻʴʲʳʴʽʹʸʵʸʼ);
		ʿʹʼʺˀʷʸˁʶʾʽ = ʽʽʿʿʾʲʵʽʼʷˀ.ʸʴʺˀʻˀˀʾʴʹʶ(ref ʻʴʲʳʴʽʹʸʵʸʼ);
		ʴʶˁʾʽˀʺʾʿʻʽ = ʽʽʿʿʾʲʵʽʼʷˀ.ʸʴʺˀʻˀˀʾʴʹʶ(ref ʻʴʲʳʴʽʹʸʵʸʼ);
		ʴʾʵʻʹʷʶʾʵʷʲ = ʽʽʿʿʾʲʵʽʼʷˀ.ʸʴʺˀʻˀˀʾʴʹʶ(ref ʻʴʲʳʴʽʹʸʵʸʼ);
		ʵʵʲʻʸʾʻʿˁʼˀ = ʽʽʿʿʾʲʵʽʼʷˀ.ʶʻʹˁˀʻʿʽʸʼʳ(ref ʻʴʲʳʴʽʹʸʵʸʼ);
		ʿʳʴʴʲʸˀˁʵʼʼ = ʽʴʺʲʴʲʼʻˁʵʴ(ʽʽʿʿʾʲʵʽʼʷˀ, ref ʻʴʲʳʴʽʹʸʵʸʼ);
		ʵʸʻʸʶʽʿʴʶʸʿ = ʽʽʿʿʾʲʵʽʼʷˀ.ʶʻʹˁˀʻʿʽʸʼʳ(ref ʻʴʲʳʴʽʹʸʵʸʼ);
		ʺʿʾˁʺʼʸʹˀʼˁ = ʽʽʿʿʾʲʵʽʼʷˀ.ʶʻʹˁˀʻʿʽʸʼʳ(ref ʻʴʲʳʴʽʹʸʵʸʼ);
		ʷʾˀʲʸˀʺˁʻʲʼ = ʽʽʿʿʾʲʵʽʼʷˀ.ʶʻʹˁˀʻʿʽʸʼʳ(ref ʻʴʲʳʴʽʹʸʵʸʼ);
		ʸʴʷʵʵʴʻʹˀʼˁ = new byte[16];
		ʽʽʿʿʾʲʵʽʼʷˀ.ˁʸʲʻʼʽʴʿʹʵʵ(ref ʻʴʲʳʴʽʹʸʵʸʼ, ʸʴʷʵʵʴʻʹˀʼˁ, 16u);
	}

	public bool ʼʷʶʴˁʼʺʹʿʽʹ(ʽʼʲʴʲˀʸʻʸʲʹ ʽʽʿʿʾʲʵʽʼʷˀ)
	{
		chartName = ʽʽʿʿʾʲʵʽʼʷˀ.ʳˀˁʳʻʾˁʷʻʶʿ;
		metadataCache[0] = ʽʽʿʿʾʲʵʽʼʷˀ.ʾʴʸʻʻʻʾʼʺʾʽ;
		metadataCache[1] = ʽʽʿʿʾʲʵʽʼʷˀ.ˁʵʳʹˁʴˀˀʽʶʼ;
		metadataCache[2] = ʽʽʿʿʾʲʵʽʼʷˀ.ʹʺʺʲʳʸʺʶʽˁʴ;
		metadataCache[3] = ʽʽʿʿʾʲʵʽʼʷˀ.ʴˀʲʽʳʾʺʶʴʶʳ;
		metadataCache[4] = ʽʽʿʿʾʲʵʽʼʷˀ.ʴˁʼʲʼʻʺʸʼʽˁ;
		metadataCache[5] = ʽʽʿʿʾʲʵʽʼʷˀ.ʿˁʳʿʷˁʷʼʳʻʻ;
		intensities[8] = ʽʽʿʿʾʲʵʽʼʷˀ.ˁʳˀʹʼʷʹʷʹʵʵ;
		intensities[0] = ʽʽʿʿʾʲʵʽʼʷˀ.ˁʳʽʿˀʲʽʵʾʹʴ;
		intensities[3] = ʽʽʿʿʾʲʵʽʼʷˀ.ʹʺˁʵʷʻʴʼʴˀʷ;
		intensities[2] = ʽʽʿʿʾʲʵʽʼʷˀ.ʻʳʲˀʹʶʸˀʽʷʼ;
		intensities[1] = ʽʽʿʿʾʲʵʽʼʷˀ.ʳˁʽʼˀʶʴʻʲʳʸ;
		intensities[6] = ʽʽʿʿʾʲʵʽʼʷˀ.ʽʼʺʽʸʶʷʶˁʾˁ;
		intensities[9] = ʽʽʿʿʾʲʵʽʼʷˀ.ʲʶʹʾˀʳˀʵʴʲʸ;
		intensities[7] = ʽʽʿʿʾʲʵʽʼʷˀ.ʿʿʲʵʾʴˁʽʹʸʻ;
		intensities[4] = ʽʽʿʿʾʲʵʽʼʷˀ.ʳˀʿʶʳʷʻʶʼʺʷ;
		intensities[5] = ʽʽʿʿʾʲʵʽʼʷˀ.ʿʹʼʺˀʷʸˁʶʾʽ;
		intensities[10] = ʽʽʿʿʾʲʵʽʼʷˀ.ʴʶˁʾʽˀʺʾʿʻʽ;
		intensities[11] = ʽʽʿʿʾʲʵʽʼʷˀ.ʴʾʵʻʹʷʶʾʵʷʲ;
		previewStart = ʽʽʿʿʾʲʵʽʼʷˀ.ʵʵʲʻʸʾʻʿˁʼˀ;
		iconName = ʽʽʿʿʾʲʵʽʼʷˀ.ʿʳʴʴʲʸˀˁʵʼʼ;
		playlistTrack = (short)ʽʽʿʿʾʲʵʽʼʷˀ.ʵʸʻʸʶʽʿʴʶʸʿ;
		modchart = false;
		songLength = ʽʽʿʿʾʲʵʽʼʷˀ.ʷʾˀʲʸˀʺˁʻʲʼ;
		albumTrack = (short)ʽʽʿʿʾʲʵʽʼʷˀ.ʺʿʾˁʺʼʸʹˀʼˁ;
		ʺʾʾʶʳʺʴˀʼʽʾ(ʽʽʿʿʾʲʵʽʼʷˀ.ʸʴʷʵʵʴʻʹˀʼˁ);
		Debug.Log(ʽʽʿʿʾʲʵʽʼʷˀ.ʾʴʸʻʻʻʾʼʺʾʽ);

	public void ʺʾʾʶʳʺʴˀʼʽʾ(byte[] ʷˁʿʴʸʶʳʸʲʻʲ)
	{
		_ = checksum;
		checksum.SetData(ʷˁʿʴʸʶʳʸʲʻʲ);
		scores.ʷˁʿʴʸʶʳʸʲʻʲ = checksum;
