import librosa
from pathlib import Path

music = Path(__file__).resolve().parents[3] / "exampleMusic"
song = music / "Slim Hustla - Codeine Cups (feat. DJ ÆDIDIAS).wav"

y, sr = librosa.load("../../../exampleMusic/Slim Hustla - Codeine Cups (feat. DJ ÆDIDIAS).wav")
tempo, beats = librosa.beat.beat_track(y=y, sr=sr)

print(tempo)