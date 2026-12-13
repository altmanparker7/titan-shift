// Decompile every function whose entry is in [from,to) and print the lines matching a regex.
// Usage: -postScript GrepDecomp.java <from> <to> <regex>
import ghidra.app.script.GhidraScript;
import ghidra.app.decompiler.*;
import ghidra.program.model.address.Address;
import ghidra.program.model.listing.*;
import java.util.regex.*;

public class GrepDecomp extends GhidraScript {
    @Override
    public void run() throws Exception {
        String[] a = getScriptArgs();
        Address from = toAddr(a[0]), to = toAddr(a[1]);
        Pattern p = Pattern.compile(a[2]);
        DecompInterface di = new DecompInterface();
        di.openProgram(currentProgram);
        FunctionIterator it = currentProgram.getFunctionManager().getFunctions(from, true);
        int n = 0;
        while (it.hasNext()) {
            Function f = it.next();
            if (f.getEntryPoint().compareTo(to) >= 0) break;
            DecompileResults r = di.decompileFunction(f, 60, monitor);
            if (r == null || !r.decompileCompleted()) { println("FAIL " + f.getName()); continue; }
            n++;
            String[] lines = r.getDecompiledFunction().getC().split("\n");
            int hits = 0;
            for (String l : lines) {
                if (p.matcher(l).find()) {
                    if (hits == 0) println("## " + f.getName() + " @ " + f.getEntryPoint() + " (" + lines.length + " lines)");
                    println("   " + l.trim());
                    if (++hits >= 12) break;
                }
            }
        }
        println("decompiled " + n + " functions");
    }
}
