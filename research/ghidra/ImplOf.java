// Usage: -postScript ImplOf.java "kids::placeable::level::FollowCamera" ...
// Prints: NAME <TAB> IMPL <TAB> SIG, extracted from the registration function's decompilation text.
import ghidra.app.script.GhidraScript;
import ghidra.app.decompiler.*;
import ghidra.program.model.address.Address;
import ghidra.program.model.listing.*;
import ghidra.program.model.mem.*;
import ghidra.program.model.symbol.*;
import java.util.*;
import java.util.regex.*;

public class ImplOf extends GhidraScript {
    @Override
    public void run() throws Exception {
        Memory mem = currentProgram.getMemory();
        ReferenceManager rm = currentProgram.getReferenceManager();
        DecompInterface di = new DecompInterface();
        di.openProgram(currentProgram);
        Set<Address> done = new HashSet<>();
        Pattern pImpl = Pattern.compile("\\[5\\] = (FUN_[0-9a-fA-F]+)");
        Pattern pSig  = Pattern.compile("\\[3\\] = \"([^\"]*)\"");
        for (String needle : getScriptArgs()) {
            byte[] nb = needle.getBytes("ISO-8859-1");
            Address a = mem.getMinAddress();
            while (a != null) {
                Address hit = mem.findBytes(a, nb, null, true, monitor);
                if (hit == null) break;
                a = hit.add(1);
                StringBuilder full = new StringBuilder(); try { for (int i = 0; i < 200; i++) { byte bb = mem.getByte(hit.add(i)); if (bb == 0) break; full.append((char)(bb & 0xff)); } } catch (Exception e) { }
                for (Reference r : rm.getReferencesTo(hit)) {
                    Function f = getFunctionContaining(r.getFromAddress());
                    if (f == null) continue;
                    if (!done.add(f.getEntryPoint())) continue;
                    if (f.getBody().getNumAddresses() > 0x600) continue;
                    String impl = "?", sig = "?";
                    try {
                        DecompileResults res = di.decompileFunction(f, 90, monitor);
                        if (res != null && res.decompileCompleted()) {
                            String c = res.getDecompiledFunction().getC();
                            Matcher m1 = pImpl.matcher(c);
                            if (m1.find()) impl = m1.group(1);
                            Matcher m2 = pSig.matcher(c);
                            if (m2.find()) sig = m2.group(1);
                        }
                    } catch (Exception e) { }
                    if (!impl.equals("?")) println("@@ " + needle + "\t" + impl + "\t" + sig + "\t" + f.getEntryPoint());
                }
            }
        }
        di.dispose();
    }
}
