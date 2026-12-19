	public sealed class EventsCollection : IEnumerable<MidiEvent>, IEnumerable
	{
		private readonly List<MidiEvent> _events = new List<MidiEvent>();

		public MidiEvent this[int index]
		{
			get
			{
				ThrowIfArgument.IsInvalidIndex("index", index, _events.Count);
				return _events[index];
			}
		}

		public int Count => _events.Count;

		internal EventsCollection()
		{
		}

		public void Add(MidiEvent midiEvent)
		{
			ThrowIfArgument.IsNull("midiEvent", midiEvent);
			_events.Add(midiEvent);
		}

		public IEnumerator<MidiEvent> GetEnumerator()
		{
			return _events.GetEnumerator();
		}

		IEnumerator IEnumerable.GetEnumerator()
		{
			return _events.GetEnumerator();

		public EventsCollection Events { get; } = new EventsCollection();

		public TrackChunk()
			: base("MTrk")
		{
		}

		protected override void ReadContent(MidiReader reader, ReadingSettings settings, uint size)
		{
			long num = reader.Position + size;
			bool flag = false;
			byte? channelEventStatusByte = null;
			while (reader.Position < num && !reader.EndReached)
			{
				MidiEvent midiEvent = ReadEvent(reader, settings, ref channelEventStatusByte);
				if (midiEvent != null)
				{
					if (midiEvent is EndOfTrackEvent)
					{
						flag = true;
						break;
					}
					Events.Add(midiEvent);
				}
			}

		private MidiEvent ReadEvent(MidiReader reader, ReadingSettings settings, ref byte? channelEventStatusByte)
		{
			long num = reader.ReadVlqLongNumber();
			if (num < 0)
			{
				num = 0L;
			}
			totalAbsoluteTime += num;
			byte b = reader.ReadByte();
			if (b <= (byte)SevenBitNumber.MaxValue)
			{
				if (!channelEventStatusByte.HasValue)
				{
					throw new UnexpectedRunningStatusException();
				}
				b = channelEventStatusByte.Value;
				reader.Position--;
			}
			MidiEvent midiEvent = EventReaderFactory.GetReader(b, smfOnly: true).Read(reader, settings, b);
			if (settings.SilentNoteOnPolicy == SilentNoteOnPolicy.NoteOff)
			{
				NoteOnEvent noteOnEvent = midiEvent as NoteOnEvent;
				if ((byte?)noteOnEvent?.Velocity == 0)
				{
					midiEvent = new NoteOffEvent
					{
						DeltaTime = noteOnEvent.DeltaTime,
						Channel = noteOnEvent.Channel,
						NoteNumber = noteOnEvent.NoteNumber
					};
				}
			}
			if (midiEvent is ChannelEvent)
			{
				channelEventStatusByte = b;
			}
			midiEvent.AbsoluteTime = totalAbsoluteTime;
