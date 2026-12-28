% S317 (36-5, BO13): Cello der TU Berlin (SOFA, einseitiges Spektrum, 32 Mikrofone, 44,1 kHz, Pascal).
% Schreibt je Ton das Leistungsspektrum des gehaltenen Teils, gemittelt ueber die 32 Mikrofone.
% Aufruf: octave-cli tu_cello_export.m <ordner mit */*/*.sofa> <zielordner> [<teil ab 1> <teile>]; Teile laufen nebeneinander.
% Das Verzeichnis steht dann in verzeichnis_<teil>.tsv.
% Welch: Hann, 32768 Punkte, halbe Ueberlappung; Einheit Pa^2 je Linie (Summe der Linien = mittleres Quadrat).
pkg load netcdf
a = argv(); ordner = a{1}; ziel = a{2}; teil = 1; teile = 1;
if numel(a) > 3, teil = str2double(a{3}); teile = str2double(a{4}); end
liste = dir(fullfile(ordner, '*', '*', '*.sofa'));
n = 32768; w = 0.5 - 0.5 * cos(2 * pi * (0:n-1)' / n);
fid = fopen(fullfile(ziel, sprintf('verzeichnis_%d.tsv', teil)), 'w');
fprintf(fid, 'datei\tstaerke\tmidi\tstimmton\tbloecke\tdauer_s\tlw_db\n');
for k = teil:teile:numel(liste)
  f = fullfile(liste(k).folder, liste(k).name);
  X = squeeze(complex(ncread(f, 'Data.Real'), ncread(f, 'Data.Imag')));
  if size(X, 1) < size(X, 2), X = X.'; end
  X(2:end-1, :) = X(2:end-1, :) / 2;            % Dokumentation Gl. 1: einseitig, Linien doppelt
  x = real(ifft([X; conj(X(end-1:-1:2, :))]));
  sp = double(ncread(f, 'SteadyPart'));
  y = x(max(1, round(sp(1))):min(size(x, 1), round(sp(2))), :);
  if size(y, 1) < n, y = [y; zeros(n - size(y, 1), size(y, 2))]; end
  bl = floor((size(y, 1) - n) / (n / 2)) + 1;
  P = zeros(n / 2 + 1, 1);
  for b = 1:bl
    z = fft(y((b - 1) * n / 2 + (1:n), :) .* w);
    P = P + mean(abs(z(1:n/2+1, :)) .^ 2, 2);
  end
  P = 2 * P / bl / (n * sum(w .^ 2));
  [~, stamm] = fileparts(liste(k).name);
  if ~isempty(strfind(stamm, '_ff_')), st = 'ff'; else, st = 'pp'; end
  g = fopen(fullfile(ziel, [stamm '.f32']), 'w'); fwrite(g, single(P), 'float32'); fclose(g);
  stimm = ncread(f, 'SourceTuningFrequency');
  lw = 10 * log10(mean(mean(y .^ 2)) / 4e-10) + 10 * log10(54.63);
  fprintf(fid, '%s.f32\t%s\t%d\t%.1f\t%d\t%.2f\t%.2f\n', stamm, st, ncread(f, 'MIDINote'), double(stimm(1)), bl, size(y, 1) / 44100, lw);
  fflush(fid);
end
fclose(fid);
printf('fertig: %d\n', numel(liste));
