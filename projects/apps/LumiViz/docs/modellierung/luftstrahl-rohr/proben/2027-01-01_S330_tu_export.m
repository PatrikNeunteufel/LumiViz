% S330 (38-4, FL22 a): single tones of the modern flute of TU Berlin (SOFA, one-sided spectrum, 32 microphones, 44.1 kHz, Pascal).
% Writes every tone as raw float32 (frames x 32, interleaved), the directory of the tones (with the steady part of the database) and the directions of the microphones.
% Call: octave-cli tu_export.m <folder with */*/*.sofa> <target folder> [<part from 1> <parts>]; the parts run side by side.
pkg load netcdf
a = argv(); folder = a{1}; target = a{2}; part = 1; parts = 1;
if numel(a) > 3, part = str2double(a{3}); parts = str2double(a{4}); end
list = dir(fullfile(folder, '*', '*', '*.sofa'));
fid = fopen(fullfile(target, sprintf('tones_%d.tsv', part)), 'w');
for k = part:parts:numel(list)
  f = fullfile(list(k).folder, list(k).name);
  X = squeeze(complex(ncread(f, 'Data.Real'), ncread(f, 'Data.Imag')));
  if size(X, 1) < size(X, 2), X = X.'; end
  X(2:end-1, :) = X(2:end-1, :) / 2;            % documentation Eq. 1: one-sided, lines doubled
  x = real(ifft([X; conj(X(end-1:-1:2, :))]));
  sp = double(ncread(f, 'SteadyPart'));
  [~, stem] = fileparts(list(k).name);
  if ~isempty(strfind(stem, '_ff_')), st = 'ff'; else, st = 'pp'; end
  g = fopen(fullfile(target, [stem '.f32']), 'w'); fwrite(g, single(x.'), 'float32'); fclose(g);
  fprintf(fid, '%s.f32\t%s\t%d\t%.3f\t%d\t%d\t%d\n', stem, st, ncread(f, 'MIDINote'), ncread(f, 'SourceTuningFrequency'), size(x, 2), round(sp(1)), round(sp(2)));
  if k == 1
    dlmwrite(fullfile(target, 'microphones.tsv'), squeeze(ncread(f, 'ReceiverPosition')), 'delimiter', '\t', 'precision', '%.5f');
  end
end
fclose(fid);
