import java.awt.*;
import java.awt.image.BufferedImage;
import java.nio.file.*;
import javax.imageio.ImageIO;

/** Generate full-release resource overlays without changing the upstream originals. */
class RebornBrand {
    public static void main(String[] args) throws Exception {
        Path source = Path.of("app/src/main/res");
        try (var values = Files.newDirectoryStream(source, "values*")) {
            for (var dir : values) {
                Path strings = dir.resolve("strings.xml");
                if (!Files.exists(strings) || !Files.readString(strings).contains("name=\"app_name\"")) continue;
                Path overlay = Path.of("app/src/fullRelease/res").resolve(dir.getFileName());
                Files.createDirectories(overlay);
                Files.writeString(overlay.resolve("brand.xml"),
                    "<resources><string name=\"app_name\">Nuvio Reborn</string></resources>");
            }
        }
        int count = 0;
        try (var paths = Files.walk(source)) {
            for (Path path : paths.filter(p -> p.getFileName().toString()
                    .matches("(ic_launcher|banner|app_logo_wordmark)(_[a-z_]+)?[.]png")).toList()) {
                BufferedImage icon = ImageIO.read(path.toFile());
                int w = icon.getWidth(), h = icon.getHeight();
                boolean square = w == h;
                int band = Math.round(h * (square ? .20f : .22f));
                var out = new BufferedImage(w,h,BufferedImage.TYPE_INT_ARGB);
                var g = out.createGraphics();
                g.setRenderingHint(RenderingHints.KEY_INTERPOLATION, RenderingHints.VALUE_INTERPOLATION_BICUBIC);
                g.setRenderingHint(RenderingHints.KEY_TEXT_ANTIALIASING, RenderingHints.VALUE_TEXT_ANTIALIAS_ON);
                boolean word = path.getFileName().toString().startsWith("app_logo");
                if (!word) {
                    g.setColor(new Color(icon.getRGB(0,0)));
                    g.fillRect(0,0,w,h);
                }
                int artH = h - band - h/12, artW = Math.round(w * (float)artH/h);
                g.drawImage(icon,(w-artW)/2,0,artW,artH,null);
                int y = artH;
                if (!word && !square) {
                    g.drawImage(icon,0,0,w,h,null);
                    y = h - band - h/16;
                }
                Font font = new Font("SansSerif", Font.BOLD, band);
                var box = font.createGlyphVector(g.getFontRenderContext(),"REBORN").getVisualBounds();
                double scale = Math.min(.70*h/box.getWidth() * (square ? 1 : 1.55), band*.72/box.getHeight());
                int bw = (int)Math.ceil(box.getWidth()*scale + band*.55);
                g.setColor(Color.WHITE);
                g.fillRect((w-bw)/2,y,bw,band);
                g.setColor(Color.BLACK);
                g.translate(w/2.0,y+band/2.0);
                g.scale(scale,scale);
                g.setFont(font);
                g.drawString("REBORN",(float)-box.getCenterX(),(float)-box.getCenterY());
                g.dispose();
                Path dest = Path.of("app/src/fullRelease/res").resolve(source.relativize(path));
                Files.createDirectories(dest.getParent());
                ImageIO.write(out,"png",dest.toFile());
                count++;
            }
        }
        if (count < 12) throw new IllegalStateException("Missing brand inputs");
        System.out.println("Generated "+count+" Reborn resource overlays");
    }
}
