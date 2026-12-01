pkg load netcdf
arg = argv(); ordner = arg{1};
liste = dir(fullfile(ordner, '*.sofa'));
for k = 1:numel(liste)
  f = fullfile(ordner, liste(k).name);
  re = ncread(f, 'Data.Real'); im = ncread(f, 'Data.Imag');
  X = squeeze(re + 1i * im);
  if size(X, 1) < size(X, 2), X = X.'; end
  x = real(ifft([X; conj(X(end-1:-1:2, :))]));
  m = ncread(f, 'MIDINote');
  save('-v6', strrep(f, '.sofa', '.mat'), 'x', 'm');
  printf('%s midi %d, %.2f s, %d Kanaele\n', liste(k).name, m, size(x,1)/44100, size(x,2));
end
