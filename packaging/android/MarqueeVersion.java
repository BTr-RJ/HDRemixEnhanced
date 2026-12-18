package org.ssf2t.hdremix.dev;

import java.util.regex.Matcher;
import java.util.regex.Pattern;

final class MarqueeVersion implements Comparable<MarqueeVersion> {
    private static final Pattern VERSION = Pattern.compile(
        "^v?((?:0|[1-9][0-9]{0,5})\\.(?:0|[1-9][0-9]{0,5})\\.(?:0|[1-9][0-9]{0,5}))" +
        "(?:-([0-9A-Za-z-]+(?:\\.[0-9A-Za-z-]+)*))?(?:\\+[0-9A-Za-z-]+(?:\\.[0-9A-Za-z-]+)*)?$");
    private static final Pattern BETA = Pattern.compile("(?:beta|rc)[0-9]*");
    private final int[] core;
    private final String[] prerelease;

    private MarqueeVersion(String numbers, String suffix) {
        core = java.util.Arrays.stream(numbers.split("\\.")).mapToInt(Integer::parseInt).toArray();
        prerelease = suffix == null ? new String[0] : suffix.split("\\.");
    }

    static MarqueeVersion parse(String text) {
        if (text.equals("0.50") || text.equals("v0.50")) text = "0.50.0";
        Matcher match = VERSION.matcher(text);
        if (!match.matches()) return null;
        MarqueeVersion version = new MarqueeVersion(match.group(1), match.group(2));
        for (String id : version.prerelease) {
            if (numeric(id) && id.length() > 1 && id.charAt(0) == '0') return null;
        }
        return version;
    }

    boolean acceptedBy(String channel, boolean prereleaseFlag) {
        if (prerelease.length == 0) return !prereleaseFlag;
        return channel.equals("dev") || (channel.equals("beta") && BETA.matcher(prerelease[0]).matches());
    }

    @Override public int compareTo(MarqueeVersion other) {
        for (int i = 0; i < core.length; ++i) {
            int order = Integer.compare(core[i], other.core[i]);
            if (order != 0) return order;
        }
        if (prerelease.length == 0 || other.prerelease.length == 0) {
            return Boolean.compare(other.prerelease.length != 0, prerelease.length != 0);
        }
        for (int i = 0; i < Math.min(prerelease.length, other.prerelease.length); ++i) {
            String left = prerelease[i], right = other.prerelease[i];
            boolean leftNumber = numeric(left), rightNumber = numeric(right);
            if (leftNumber != rightNumber) return leftNumber ? -1 : 1;
            if (leftNumber && left.length() != right.length()) return Integer.compare(left.length(), right.length());
            int order = left.compareTo(right);
            if (order != 0) return order;
        }
        return Integer.compare(prerelease.length, other.prerelease.length);
    }

    private static boolean numeric(String id) {
        return id.chars().allMatch(ch -> ch >= '0' && ch <= '9');
    }
}
