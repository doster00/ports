// NAudio's WaveOutEvent/WaveOut replaced by OpenAL streaming (no winmm on Linux). Same members, same event rules.
using System;
using System.Collections.Generic;
using System.Runtime.InteropServices;
using System.Threading;
using NAudio.Wave;

namespace KynShim
{
    static class AL
    {
        const string L = "libopenal.so.1";
        [DllImport(L)] public static extern void alGenSources(int n, out uint s);
        [DllImport(L)] public static extern void alDeleteSources(int n, ref uint s);
        [DllImport(L)] public static extern void alGenBuffers(int n, [Out] uint[] b);
        [DllImport(L)] public static extern void alDeleteBuffers(int n, uint[] b);
        [DllImport(L)] public static extern void alSourcePlay(uint s);
        [DllImport(L)] public static extern void alSourcePause(uint s);
        [DllImport(L)] public static extern void alSourceStop(uint s);
        [DllImport(L)] public static extern void alSourcei(uint s, int p, int v);
        [DllImport(L)] public static extern void alSourcef(uint s, int p, float v);
        [DllImport(L)] public static extern void alGetSourcei(uint s, int p, out int v);
        [DllImport(L)] public static extern void alSourceQueueBuffers(uint s, int n, ref uint b);
        [DllImport(L)] public static extern void alSourceUnqueueBuffers(uint s, int n, out uint b);
        [DllImport(L)] public static extern void alBufferData(uint b, int fmt, byte[] d, int size, int freq);
        public const int BUFFER = 0x1009, STATE = 0x1010, PLAYING = 0x1012, PAUSED = 0x1013, PROCESSED = 0x1016, GAIN = 0x100A, RELATIVE = 0x202, SAMPLE_OFFSET = 0x1025;
        public const int MONO16 = 0x1101, STEREO16 = 0x1103;
    }

    public class WaveOutEvent : IWavePlayer, IDisposable
    {
        const int Count = 4;
        static readonly List<WaveOutEvent> Active = new List<WaveOutEvent>();
        static Thread _thread;

        readonly object _lock = new object();
        IWaveProvider _src; WaveFormat _fmt; bool _float; int _bytes, _alFmt;
        uint _source; uint[] _bufs; Queue<uint> _free; byte[] _in, _out;
        volatile PlaybackState _state = PlaybackState.Stopped; bool _ended; long _played; float _volume = 1f;

        public int DeviceNumber { get; set; }
        public int DesiredLatency { get; set; }
        public int NumberOfBuffers { get; set; }
        public PlaybackState PlaybackState { get { return _state; } }
        public WaveFormat OutputWaveFormat { get { return _fmt; } }
        public event EventHandler<StoppedEventArgs> PlaybackStopped;

        public float Volume { get { return _volume; } set { _volume = value; lock (_lock) if (_source != 0) AL.alSourcef(_source, AL.GAIN, value); } }

        public void Init(IWaveProvider provider)
        {
            _src = provider; _fmt = provider.WaveFormat;
            _float = _fmt.BitsPerSample == 32;
            if ((_fmt.BitsPerSample != 16 && !_float) || _fmt.Channels > 2) throw new NotSupportedException("wave format " + _fmt);
            _alFmt = _fmt.Channels == 2 ? AL.STEREO16 : AL.MONO16;
            _bytes = _fmt.SampleRate / 10 * _fmt.BlockAlign; // 100 ms
            _in = new byte[_bytes]; _out = _float ? new byte[_bytes / 2] : _in;
        }

        public void Play()
        {
            if (_src == null) throw new InvalidOperationException("Must call Init first");
            lock (_lock)
            {
                if (_state == PlaybackState.Playing) return;
                if (_source == 0)
                {
                    AL.alGenSources(1, out _source); _bufs = new uint[Count]; AL.alGenBuffers(Count, _bufs);
                    AL.alSourcei(_source, AL.RELATIVE, 1);
                }
                if (_state == PlaybackState.Stopped) { _free = new Queue<uint>(_bufs); _ended = false; _played = 0; }
                AL.alSourcef(_source, AL.GAIN, _volume);
                bool resume = _state == PlaybackState.Paused; _state = PlaybackState.Playing;
                if (resume) AL.alSourcePlay(_source);
            }
            lock (Active)
            {
                if (!Active.Contains(this)) Active.Add(this);
                if (_thread == null) { _thread = new Thread(Service) { IsBackground = true, Name = "KynMusic", Priority = ThreadPriority.AboveNormal }; _thread.Start(); }
                Monitor.Pulse(Active);
            }
        }

        public void Pause()
        {
            lock (_lock) if (_state == PlaybackState.Playing) { _state = PlaybackState.Paused; AL.alSourcePause(_source); }
        }

        public void Stop()
        {
            // The service thread raises PlaybackStopped, as NAudio's own playback thread does.
            lock (_lock) { if (_state == PlaybackState.Stopped) return; _state = PlaybackState.Stopped; Drain(); }
            lock (Active) Monitor.Pulse(Active);
        }

        void Drain() { if (_source == 0) return; AL.alSourceStop(_source); AL.alSourcei(_source, AL.BUFFER, 0); }

        public long GetPosition()
        {
            lock (_lock)
            {
                if (_source == 0 || _state == PlaybackState.Stopped) return 0;
                int off; AL.alGetSourcei(_source, AL.SAMPLE_OFFSET, out off);
                return _played + (long)off * _fmt.BlockAlign;
            }
        }

        // Returns false when this player is finished.
        bool Step()
        {
            Exception error = null;
            lock (_lock)
            {
                if (_state == PlaybackState.Paused) return true;
                if (_state == PlaybackState.Playing)
                {
                    int n; AL.alGetSourcei(_source, AL.PROCESSED, out n);
                    while (n-- > 0) { uint b; AL.alSourceUnqueueBuffers(_source, 1, out b); _free.Enqueue(b); _played += _bytes; }
                    while (!_ended && _free.Count > 0)
                    {
                        int got = 0;
                        try { while (got < _bytes) { int r = _src.Read(_in, got, _bytes - got); if (r <= 0) break; got += r; } }
                        catch (Exception e) { error = e; got = 0; }
                        if (got <= 0) { _ended = true; break; }
                        int size = got;
                        if (_float) size = ToS16(got);
                        uint b = _free.Dequeue(); AL.alBufferData(b, _alFmt, _out, size, _fmt.SampleRate); AL.alSourceQueueBuffers(_source, 1, ref b);
                        if (_free.Count >= Count - 1) break; // start sounding after the first buffer
                    }
                    int st; AL.alGetSourcei(_source, AL.STATE, out st);
                    if (st != AL.PLAYING && _free.Count < Count) AL.alSourcePlay(_source);
                    if (!(_ended && _free.Count == Count)) return true;
                    _state = PlaybackState.Stopped; Drain();
                }
            }
            var h = PlaybackStopped; if (h != null) try { h(this, new StoppedEventArgs(error)); } catch (Exception e) { Console.WriteLine("[kyn] PlaybackStopped: " + e.Message); }
            return false;
        }

        unsafe int ToS16(int bytes)
        {
            int n = bytes / 4;
            fixed (byte* i = _in) fixed (byte* o = _out)
            {
                float* f = (float*)i; short* s = (short*)o;
                for (int k = 0; k < n; k++) { float v = f[k] * 32767f; s[k] = v >= 32767f ? short.MaxValue : v <= -32768f ? short.MinValue : (short)v; }
            }
            return n * 2;
        }

        static void Service()
        {
            var list = new List<WaveOutEvent>();
            while (true)
            {
                lock (Active) { if (Active.Count == 0) Monitor.Wait(Active); else Monitor.Wait(Active, 30); list.Clear(); list.AddRange(Active); }
                foreach (var p in list)
                {
                    bool keep; try { keep = p.Step(); } catch (Exception e) { Console.WriteLine("[kyn] music: " + e.Message); keep = false; }
                    if (!keep) lock (Active) { if (p._state == PlaybackState.Stopped) Active.Remove(p); }
                }
            }
        }

        public void Dispose()
        {
            Stop();
            lock (_lock) { if (_source != 0) { Drain(); AL.alDeleteSources(1, ref _source); AL.alDeleteBuffers(Count, _bufs); _source = 0; } _src = null; }
        }
    }

    public class WaveOut { public static int DeviceCount { get { return 1; } } }
}
