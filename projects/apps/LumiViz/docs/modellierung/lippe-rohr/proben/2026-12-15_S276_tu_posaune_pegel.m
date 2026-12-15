% S276: Pegel je Ton der TU-Datenbank (Tenorposaune pp / ff), nach 2026-11-17_S203_kq33_tu_lautheit.m.
% Je SOFA-Datei: Ton aus dem einseitigen Spektrum, auf 48 kHz, K-Bewertung (BS.1770), Leistung gemittelt ueber die
% 32 Mikrofone; Momentary (0,4 s, Schritt 0,1 s):
%   L_max  = hoechster Wert,
%   L_dauer = Median der Werte, die hoechstens 10 dB unter dem hoechsten liegen (gehaltener Teil des Tons).
% Aufruf: octave-cli tu_pegel.m <ordner mit *.sofa (rekursiv)> <ausgabe.tsv>
pkg load netcdf
pkg load signal
arg = argv();
ordner = arg{1};
aus = arg{2};
b1 = [1.53512485958697, -2.69169618940638, 1.19839281085285]; a1 = [1.0, -1.69065929318241, 0.73248077421585];
b2 = [1.0, -2.0, 1.0];                                        a2 = [1.0, -1.99004745483398, 0.99007225036621];
fs = 48000; n = round(0.4 * fs); h = round(0.1 * fs);
liste = dir(fullfile(ordner, '*', '*', '*.sofa'));
fid = fopen(aus, 'w');
fprintf(fid, 'datei\tmidi\tL_max\tL_dauer\tdauer_s\n');
for k = 1:numel(liste)
  f = fullfile(liste(k).folder, liste(k).name);
  re = ncread(f, 'Data.Real'); im = ncread(f, 'Data.Imag');
  X = squeeze(re + 1i * im);
  if size(X, 1) < size(X, 2), X = X.'; end
  x = real(ifft([X; conj(X(end-1:-1:2, :))]));
  x = resample(x, 160, 147);
  y = filter(b2, a2, filter(b1, a1, x));
  c = [0; cumsum(mean(y .^ 2, 2))];
  m = -0.691 + 10 * log10((c(n+1:h:end) - c(1:h:end-n)) / n);
  Lmax = max(m);
  Ldauer = median(m(m > Lmax - 10));
  midi = ncread(f, 'MIDINote');
  fprintf(fid, '%s\t%d\t%.3f\t%.3f\t%.3f\n', liste(k).name, midi, Lmax, Ldauer, size(x, 1) / fs);
  if mod(k, 10) == 0, printf('%d / %d\n', k, numel(liste)); fflush(stdout); end
end
fclose(fid);
printf('fertig: %d Dateien -> %s\n', numel(liste), aus);
