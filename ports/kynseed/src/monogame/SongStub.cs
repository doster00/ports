// MediaPlayer songs are not used by the game (it streams music through NAudio).
using System;
namespace Microsoft.Xna.Framework.Media
{
    public sealed partial class Song
    {
        private void PlatformInitialize(string fileName) { }
        internal void SetEventHandler(FinishedPlayingHandler handler) { }
        void PlatformDispose(bool disposing) { }
        internal void Play(TimeSpan? startPosition) { throw new NotSupportedException("MediaPlayer"); }
        internal void Resume() { }
        internal void Pause() { }
        internal void Stop() { }
        internal float Volume { get; set; }
        public TimeSpan Position { get { return TimeSpan.Zero; } }
        private Album PlatformGetAlbum() { return null; }
        private Artist PlatformGetArtist() { return null; }
        private Genre PlatformGetGenre() { return null; }
        private TimeSpan PlatformGetDuration() { return _duration; }
        private bool PlatformIsProtected() { return false; }
        private bool PlatformIsRated() { return false; }
        private string PlatformGetName() { return System.IO.Path.GetFileNameWithoutExtension(_name); }
        private int PlatformGetPlayCount() { return _playCount; }
        private int PlatformGetRating() { return 0; }
        private int PlatformGetTrackNumber() { return 0; }
    }
}
