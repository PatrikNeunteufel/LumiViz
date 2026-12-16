% S279 (AT1 a / AT2 a): TU-Einzeltoene (SOFA, einseitiges Spektrum, 32 Mikrofone, 44,1 kHz) als rohe float32-Dateien
% (Rahmen x 32, verschraenkt) und ein Verzeichnis fuer die Probe.
% Aufruf: octave-cli tu_export.m <ordner mit */*/*.sofa> <zielordner>
pkg load netcdf
a = argv(); ordner = a{1}; ziel = a{2};
liste = dir(fullfile(ordner, '*', '*', '*.sofa'));
fid = fopen(fullfile(ziel, 'verzeichnis.tsv'), 'w');
fprintf(fid, 'datei\tinstrument\tstaerke\tmidi\trate\tkanaele\trahmen\tsteady_a\tsteady_b\n');
for k = 1:numel(liste)
  f = fullfile(liste(k).folder, liste(k).name);
  X = complex(ncread(f, 'Data.Real'), ncread(f, 'Data.Imag'));
  X = squeeze(X);
  x = real(ifft([X; conj(X(end-1:-1:2, :))]));
  sp = ncread(f, 'SteadyPart');
  [~, stamm] = fileparts(liste(k).name);
  if strncmp(stamm, 'Trumpet', 7), inst = 'trumpet'; else, inst = 'trombone'; end
  if ~isempty(strfind(stamm, '_ff_')), st = 'ff'; else, st = 'pp'; end
  aus = fullfile(ziel, [stamm '.f32']);
  g = fopen(aus, 'w'); fwrite(g, single(x.'), 'float32'); fclose(g);
  fprintf(fid, '%s.f32\t%s\t%s\t%d\t44100\t%d\t%d\t%d\t%d\n', stamm, inst, st, ncread(f, 'MIDINote'), ...
          size(x, 2), size(x, 1), sp(1), sp(2));
  if mod(k, 20) == 0, printf('%d / %d\n', k, numel(liste)); fflush(stdout); end
end
fclose(fid);
printf('fertig: %d\n', numel(liste));
