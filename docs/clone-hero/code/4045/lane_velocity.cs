// Build 1.0.0.4045, DrumsPlayer, copied unchanged from ilspycmd output of Assembly-CSharp.dll (2026-11-29, session e389ad0a). See lane_velocity.md.
// (1) the per-lane velocity store and its reset:
	private struct ʽʵʵʸʶʻʺʻʸʲʵ
	{
		public int ʸʻʴʲʳʲʻʺʼʽˀ;

		public int ˁʴʵˁˁʸʺʽʼʸʿ;

		public int ʼʺʶʵˁʷʽʶʳʴʴ;

		public int ʼʹˀʽʴʻʵˁʼʺʽ;

		public int ʼʾˀʲʼʷˁʸʵʿʾ;

		public int ʵʺʾʳʿʶʵˀʼʻʶ;

		public int ʲʿʻʼʿʺʳʴʿʾʼ;

		public int ʿʽʶʾʽʲʶʾʻʵʼ;

		public void ʶˁʲʺˀˀʻʾʾʾʵ()
		{
			ʸʻʴʲʳʲʻʺʼʽˀ = (ˁʴʵˁˁʸʺʽʼʸʿ = (ʼʺʶʵˁʷʽʶʳʴʴ = (ʼʹˀʽʴʻʵˁʼʺʽ = -1)));
			ʼʾˀʲʼʷˁʸʵʿʾ = (ʵʺʾʳʿʶʵˀʼʻʶ = (ʲʿʻʼʿʺʳʴʿʾʼ = (ʿʽʶʾʽʲʶʾʻʵʼ = -1)));
		}
	}
// (2) Awake, the one caller of the reset in DrumsPlayer:
	protected override void Awake()
	{
		ʼʶʻʻʵʷʽˁˁˁʺ = 0;
		ʻʷʲʿʽʺˁʹʻʻʺ = 0;
		ʸʾʸʲʽʷʽʽʵʵʳ = false;
		ʺʲʷʻʵʸʶʼʽʺʼ = 0.0;
		ʽˁʳʳʲʸʼʶʾʺʸ = 0.0;
		ʷʷʽʹʷʹʼˁʻʴˁ = 0.0;
		ʼˁʼʶʻʲʷʽʷʻʳ = 0u;
		ʻʺʳˁʷʿʾʶʿʸʲ = 0u;
		ʽˀʻʼʶʽʸˀʾʽʴ = false;
		ʺʲʽˀʹʲʷʷʺˁʾ = false;
		ˁʺʺʷʻʼʷʾʽʴʼ = (uint)ʾʵʻʳʷʴʼʲʻʶʷ.ʲʼʽʺʿʹʽʻʵʺʶ.ˁʺʺʷʻʼʷʾʽʴʼ.CurrentValue;
		ʻˀʺʽʽʶʼʼʷʷʽ.ʶˁʲʺˀˀʻʾʾʾʵ();
// (3) the input read: each lane's value is written only when GetButtonDown is true for it (two of the eight lanes shown):
		else
		{
			if (ʾʵʻʳʷʴʼʲʻʶʷ.ʾʵʻʳʷʴʼʲʻʶʷ.GetButtonDown(1))
			{
				float axis = ʾʵʻʳʷʴʼʲʻʶʷ.ʾʵʻʳʷʴʼʲʻʶʷ.GetAxis(1);
				ʻˀʺʽʽʶʼʼʷʷʽ.ʸʻʴʲʳʲʻʺʼʽˀ = ((ʾʵʻʳʷʴʼʲʻʶʷ.ʲʼʽʺʿʹʽʻʵʺʶ.ʺˀʼʻʷʳʸʺʲʹʺ.CurrentValue == -1) ? (-1) : ((int)Math.Round((axis - 0.5f) * 2f * 127f, 0)));
				ʴʼˀʴʳʺʾˀˁʳʶ |= 1;
			}
			if (ʾʵʻʳʷʴʼʲʻʶʷ.ʾʵʻʳʷʴʼʲʻʶʷ.GetButtonDown(2))
			{
				float axis2 = ʾʵʻʳʷʴʼʲʻʶʷ.ʾʵʻʳʷʴʼʲʻʶʷ.GetAxis(2);
				ʻˀʺʽʽʶʼʼʷʷʽ.ˁʴʵˁˁʸʺʽʼʸʿ = ((ʾʵʻʳʷʴʼʲʻʶʷ.ʲʼʽʺʿʹʽʻʵʺʶ.ʺˀʼʻʷʳʸʺʲʹʺ.CurrentValue == -1) ? (-1) : ((int)Math.Round((axis2 - 0.5f) * 2f * 127f, 0)));
// (4) the hit handler's velocity pick, by the note's own pad:
	private int ʴʹʷʵʹʴʷʳʾʼʿ(ʼˀˀʸʸʶʳʼʳʸʶ ʹʿʶʾʺʾˁʴʻˁʲ)
	{
		if (ʹʿʶʾʺʾˁʴʻˁʲ.ʿˀʸʻʺʸʳʺʴʻʿ == 1)
		{
			return ʻˀʺʽʽʶʼʼʷʷʽ.ʸʻʴʲʳʲʻʺʼʽˀ;
		}
		if (ʹʿʶʾʺʾˁʴʻˁʲ.ʿˀʸʻʺʸʳʺʴʻʿ == 2)
		{
			return ʻˀʺʽʽʶʼʼʷʷʽ.ˁʴʵˁˁʸʺʽʼʸʿ;
		}
		if (ʹʿʶʾʺʾˁʴʻˁʲ.ʿˀʸʻʺʸʳʺʴʻʿ == 4)
		{
			return ʻˀʺʽʽʶʼʼʷʷʽ.ʼʺʶʵˁʷʽʶʳʴʴ;
		}
		if (ʹʿʶʾʺʾˁʴʻˁʲ.ʿˀʸʻʺʸʳʺʴʻʿ == 8)
		{
			return ʻˀʺʽʽʶʼʼʷʷʽ.ʼʹˀʽʴʻʵˁʼʺʽ;
		}
		if (ʹʿʶʾʺʾˁʴʻˁʲ.ʿˀʸʻʺʸʳʺʴʻʿ == 128)
		{
			return ʻˀʺʽʽʶʼʼʷʷʽ.ʼʾˀʲʼʷˁʸʵʿʾ;
		}
		if (ʹʿʶʾʺʾˁʴʻˁʲ.ʿˀʸʻʺʸʳʺʴʻʿ == 16)
		{
			return ʻˀʺʽʽʶʼʼʷʷʽ.ʵʺʾʳʿʶʵˀʼʻʶ;
		}
		if (ʹʿʶʾʺʾˁʴʻˁʲ.ʿˀʸʻʺʸʳʺʴʻʿ == 32)
		{
			return ʻˀʺʽʽʶʼʼʷʷʽ.ʲʿʻʼʿʺʳʴʿʾʼ;
		}
		if (ʹʿʶʾʺʾˁʴʻˁʲ.ʿˀʸʻʺʸʳʺʴʻʿ == 64)
		{
			return ʻˀʺʽʽʶʼʼʷʷʽ.ʿʽʶʾʽʲʶʾʻʵʼ;
// (5) the hit handler: its velocity pick, then the ghost and accent marks:
	protected override void ʾʼʺʻˀʵʶʸʶʻʳ(ʼˀˀʸʸʶʳʼʳʸʶ ʼʽʶʽʴʳˀˁˁʼʸ)
	{
		if ((ʼʽʶʽʴʳˀˁˁʼʸ.ʿˀʸʻʺʸʳʺʴʻʿ & 0x180) == 0 && ʼʶʻʻʵʷʽˁˁˁʺ != 0 && (ʼʽʶʽʴʳˀˁˁʼʸ.ˀʷˁʵʹʳʿʵʼʹˀ & (ʼˀˀʸʸʶʳʼʳʸʶ.ʴʴʶʹʼʳʽʵʴʳʿ.DRUMS_LANE | ʼˀˀʸʸʶʳʼʳʸʶ.ʴʴʶʹʼʳʽʵʴʳʿ.DRUMS_LANE_DOUBLE)) == 0)
		{
			ʻʺʳˁʷʿʾʶʿʸʲ++;
			if (ʻʺʳˁʷʿʾʶʿʸʲ >= 3)
			{
				ʷʷʵʻʹʻʼʻʺʾʼ();
			}
		}
		if ((ʼʽʶʽʴʳˀˁˁʼʸ.ˀʷˁʵʹʳʿʵʼʹˀ & ʼˀˀʸʸʶʳʼʳʸʶ.ʴʴʶʹʼʳʽʵʴʳʿ.DRUMS_LANE_END) != ʼˀˀʸʸʶʳʼʳʸʶ.ʴʴʶʹʼʳʽʵʴʳʿ.NONE)
		{
			ʺʲʽˀʹʲʷʷʺˁʾ = true;
			ʽˁʳʳʲʸʼʶʾʺʸ = ˀʹʳʴʸʺʳʴʷʵʽ.ʲʻʺʹʺʲʷʾʻʺʹ;
		}
		int num = ʴʹʷʵʹʴʷʳʾʼʿ(ʼʽʶʽʴʳˀˁˁʼʸ);
		if (ʼʽʶʽʴʳˀˁˁʼʸ.ʽʾʼʸʼʲʴʴʺʿʶ)
		{
			if (num < ˁʺʺʷʻʼʷʾʽʴʼ && num >= 0)
			{
				ʼʽʶʽʴʳˀˁˁʼʸ.ʹʸˀʻʵʹʼʿʽʽʺ = true;
				ʲˀʵʻʿʴʹʵʿʼʻ++;
			}
			else if (ʵˁʺʹʶʷʹʼʷʽʴ)
			{
				return;
			}
		}
		else if (ʼʽʶʽʴʳˀˁˁʼʸ.ʿʾʵʳˁˁʲʿʵʻʴ)
		{
			if (num >= ˁʺʺʷʻʼʷʾʽʴʼ && num >= 0)
			{
				ʼʽʶʽʴʳˀˁˁʼʸ.ʹʸˀʻʵʹʼʿʽʽʺ = true;
				ʴˁʿʷʹˀˀʲˀʹˀ++;
			}
			else if (ʵˁʺʹʶʷʹʼʷʽʴ)
			{
				return;
